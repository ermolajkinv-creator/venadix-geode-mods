// SPDX-License-Identifier: GPL-3.0-or-later
// Local migration of the installed iPhone only. Two instances are connected by
// an anonymous pipe, each with its own app UID via Android's debug run-as.
// No network, archive on shared storage, path arguments or root access.
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <sys/xattr.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <memory>
#include <chrono>

using std::string;
using u64 = uint64_t;
static constexpr int DIRFLAGS = O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC;
static constexpr char STAGE[] = ".winter-part";
static constexpr u64 MAGIC = 0x4957313032344231ULL;
static u64 bytes, estimate, count;
static std::map<std::pair<dev_t,ino_t>,u64> links;
static std::vector<string> targets;
static char buf[256*1024];

static void check(bool ok, const char* text) {
    if (!ok) throw std::runtime_error(text);
}
static int checked(int result, const char* what) {
    if (result < 0) throw std::runtime_error(string(what) + ": " + strerror(errno));
    return result;
}
struct FD {
    int fd;
    explicit FD(int f) : fd(checked(f,"open")) {}
    FD(const FD&) = delete;
    ~FD(){ if(fd>=0) close(fd); }
    operator int() const { return fd; }
    void finish(){ int f = fd; fd = -1; checked(close(f),"close"); }
};
static bool present(int dir, const char* name) {
    struct stat s{};
    if (!fstatat(dir,name,&s,AT_SYMLINK_NOFOLLOW)) return true;
    check(errno==ENOENT,"cannot inspect destination");
    return false;
}
static void validate(int dir) {
    FD sbin(openat(dir,"sbin",DIRFLAGS));
    struct stat s{};
    check(!fstatat(sbin,"launchd",&s,AT_SYMLINK_NOFOLLOW) && S_ISREG(s.st_mode)
          && s.st_size>0,"iPhone launchd missing");
    FD sys(openat(dir,"System",DIRFLAGS));
    FD lib(openat(sys,"Library",DIRFLAGS));
    FD core(openat(lib,"CoreServices",DIRFLAGS));
    FD plist(openat(core,"SystemVersion.plist",O_RDONLY|O_NOFOLLOW|O_NONBLOCK));
    checked(fstat(plist,&s),"plist");
    check(S_ISREG(s.st_mode) && s.st_size>0 && s.st_size<1024*1024,"bad SystemVersion");
    string data(s.st_size,0);
    check(read(plist,&data[0],data.size())==s.st_size && data.find("24B156")!=string::npos,
          "expected iOS 27.2.1 (24B156)");
}
static void writeAll(int f,const void* p,size_t n) {
    auto b = static_cast<const char*>(p);
    while(n) {
        ssize_t r=write(f,b,n);
        if(r<0 && errno==EINTR) continue;
        checked(r,"write"); check(r>0,"short write"); b+=r; n-=r;
    }
}
static void readAll(int f,void* p,size_t n) {
    auto b = static_cast<char*>(p);
    while(n) {
        ssize_t r=read(f,b,n);
        if(r<0 && errno==EINTR) continue;
        checked(r,"read"); check(r>0,"incomplete transfer"); b+=r; n-=r;
    }
}
static void put(u64 x){writeAll(1,&x,sizeof(x));}
static u64 get(){u64 x;readAll(0,&x,sizeof(x));return x;}
static void putstr(const string& s){put(s.size());writeAll(1,s.data(),s.size());}
static string take(size_t max){
    u64 n=get(); check(n<=max,"oversized field");
    string s(n,0); if(n) readAll(0,&s[0],n); return s;
}
static void status(const string& value) {
    FD f(open(".winter-state.tmp",O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW,0600));
    writeAll(f,value.data(),value.size()); f.finish();
    checked(rename(".winter-state.tmp",".winter-state"),"status");
}
static void progress() {
    using namespace std::chrono;
    static auto last = steady_clock::now() - seconds(1);
    auto now=steady_clock::now();
    if(now-last < milliseconds(500)) return;
    last=now;
    status(std::to_string(bytes)+" "+std::to_string(estimate)+" "+std::to_string(count));
}
static void pump(int from,int to,u64 len,bool receiving) {
    while(len){
        size_t n=std::min<u64>(len,sizeof(buf));
        readAll(from,buf,n); writeAll(to,buf,n);
        len-=n; bytes+=n;
        if(receiving) progress();
    }
}
static void attrs(int f,bool sending) {
    if(sending) {
        int n=flistxattr(f,buf,sizeof(buf));
        if(n<0 && errno==ENOTSUP) n=0;
        checked(n,"list attributes");
        string names(buf,n);
        for(size_t i=0;i<names.size();){
            string key(names.c_str()+i); i+=key.size()+1;
            if(key.compare(0,5,"user.")!=0) continue;
            int len=checked(fgetxattr(f,key.c_str(),buf,sizeof(buf)),"read attribute");
            putstr(key); put(len); writeAll(1,buf,len);
        }
        put(0);
    } else {
        for(;;){
            string key=take(255); if(key.empty()) break;
            check(key.compare(0,5,"user.")==0 && key.find('\0')==string::npos,"bad attribute");
            string val=take(65536);
            checked(fsetxattr(f,key.c_str(),val.data(),val.size(),0),"restore attribute");
        }
    }
}
template<class F> static void each(int dir,F action) {
    auto d=fdopendir(checked(openat(dir,".",DIRFLAGS),"read directory"));
    check(d!=nullptr,"fdopendir");
    auto release = [](DIR* handle) { closedir(handle); };
    std::unique_ptr<DIR,decltype(release)> guard(d,release);
    for(;;){
        errno=0;
        auto e=readdir(d);
        if(!e){check(!errno,"readdir");break;}
        const char* name=e->d_name;
        if(!strcmp(name,".")||!strcmp(name,".."))continue;
        struct stat st{};
        checked(fstatat(dir,name,&st,AT_SYMLINK_NOFOLLOW),"stat");
        action(name,st);
    }
}
// Only the unpublished, private staging tree can be discarded. No links followed.
static void discard(int dir,const char* name) {
    FD d(openat(dir,name,DIRFLAGS));
    checked(fchmod(d,0700),"stage mode");
    each(d,[&](const char* n,const struct stat& st){
        if(S_ISDIR(st.st_mode)) discard(d,n);
        else checked(unlinkat(d,n,0),"remove file");
    });
    checked(unlinkat(dir,name,AT_REMOVEDIR),"remove stage");
}
enum Kind : u64 { End, Directory, File, Symlink, Hardlink, Fifo };
static void sendTree(int dir,int depth,bool measure) {
    check(depth<=256,"directory depth");
    each(dir,[&](const char* name,const struct stat& s){
        Kind type=S_ISDIR(s.st_mode)?Directory:S_ISREG(s.st_mode)?File:
             S_ISLNK(s.st_mode)?Symlink:S_ISFIFO(s.st_mode)?Fifo:End;
        if(type==End) return; // transient sockets, no device nodes
        u64 id=0;
        if(type==File && s.st_nlink>1) {
            auto result=links.emplace(std::make_pair(s.st_dev,s.st_ino),links.size()+1);
            id=result.first->second;
            if(!result.second) type=Hardlink;
        }
        if(measure) {
            if(type==Directory){FD f(openat(dir,name,DIRFLAGS));sendTree(f,depth+1,true);}
            if(type==File) estimate+=s.st_size;
            return;
        }
        put(type);putstr(name);put(s.st_mode&07777);
        put(s.st_mtim.tv_sec);put(s.st_mtim.tv_nsec);
        if(type==Symlink) {
            int n=checked(readlinkat(dir,name,buf,PATH_MAX),"read link");
            check(n<PATH_MAX,"link too long"); putstr(string(buf,n));
        } else if(type==Hardlink) put(id);
        else if(type==File||type==Directory){
            FD f(openat(dir,name,type==Directory?DIRFLAGS:O_RDONLY|O_NOFOLLOW|O_NONBLOCK));
            if(type==Directory) sendTree(f,depth+1,false);
            else {put(id);put(s.st_size);pump(f,1,s.st_size,false);}
            attrs(f,true);
        }
        ++count;
    });
    if(!measure) put(End);
}
static void receiveTree(int top,int dir,const string& prefix,int depth) {
    check(depth<=256,"directory depth");
    for(;;) {
        u64 type=get(); if(type==End) break;
        check(type<=Fifo,"unknown entry");
        string name=take(NAME_MAX);
        check(!name.empty() && name!="." && name!=".." && name.find('/')==string::npos
              && name.find('\0')==string::npos,"invalid path");
        const char* n=name.c_str();
        mode_t mode=get()&07777;
        timespec t[2]={{0,UTIME_OMIT},{(time_t)get(),(long)get()}};
        if(type==Hardlink) {
            u64 id=get(); check(id>0 && id<=targets.size(),"unknown link");
            checked(linkat(top,targets[id-1].c_str(),dir,n,0),"hard link");
        } else if(type==Symlink) {
            string target=take(PATH_MAX);
            check(target.find('\0')==string::npos,"bad link");
            checked(symlinkat(target.c_str(),dir,n),"symlink");
        } else if(type==Fifo) {
            checked(mkfifoat(dir,n,mode),"fifo");
        } else {
            if(type==Directory) checked(mkdirat(dir,n,0700),"mkdir");
            FD f(openat(dir,n,type==Directory?DIRFLAGS:O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW,0600));
            if(type==Directory) receiveTree(top,f,prefix+name+"/",depth+1);
            else {
                u64 id=get();
                if(id){check(id==targets.size()+1,"link index");targets.push_back(prefix+name);}
                u64 size=get();check(size<=estimate-bytes,"size changed");pump(0,f,size,true);
            }
            attrs(f,false); checked(fchmod(f,mode),"chmod");
            checked(futimens(f,t),"time"); f.finish();
        }
        ++count;progress();
    }
}
static void sendRoot() {
    FD root(open("root",DIRFLAGS));validate(root);
    sendTree(root,0,true);links.clear();
    put(MAGIC);put(estimate);
    sendTree(root,0,false);attrs(root,true);
    check(bytes==estimate,"source changed; close iDroid");
    put(count);put(MAGIC);
}
static void receiveRoot() {
    FD lock(open(".winter-lock",O_RDWR|O_CREAT|O_NOFOLLOW,0600));
    struct flock entry{};
    entry.l_type=F_WRLCK; entry.l_whence=SEEK_SET;
    checked(fcntl(lock,F_SETLK,&entry),"already importing");
    check(!present(AT_FDCWD,"root"),"iWinter already has a system");
    try {
        status("scan");
        if(present(AT_FDCWD,STAGE)) discard(AT_FDCWD,STAGE);
        check(get()==MAGIC,"wrong transfer");
        estimate=get();
        struct statvfs space{};
        checked(statvfs(".",&space),"free space");
        u64 free=(u64)space.f_bavail*space.f_frsize;
        check(free>=estimate && free-estimate>=(1ULL<<30),"insufficient space");
        checked(mkdir(STAGE,0700),"create stage");
        FD root(open(STAGE,DIRFLAGS)); progress();
        receiveTree(root,root,"",0);attrs(root,false);
        check(bytes==estimate && get()==count && get()==MAGIC,"incomplete system");
        validate(root);
        checked(fsync(root),"sync");
        checked(syscall(SYS_renameat2,AT_FDCWD,STAGE,AT_FDCWD,"root",1 /* RENAME_NOREPLACE */),"publish");
        unlink(".winter-state");
        fprintf(stderr,"iWinter OK: %llu items, %llu bytes\n",(unsigned long long)count,(unsigned long long)bytes);
    } catch(const std::exception& e) {
        status("error "+string(e.what()));
        if(present(AT_FDCWD,STAGE)) discard(AT_FDCWD,STAGE);
        throw;
    }
}
int main(int argc,char** argv) {
    try {
        check(argc==2,"expected send or receive");
        umask(0077);
        FD files(open("files",DIRFLAGS));checked(fchdir(files),"files");
        if(!strcmp(argv[1],"send")) sendRoot();
        else if(!strcmp(argv[1],"receive")) receiveRoot();
        else check(false,"invalid operation");
        return 0;
    } catch(const std::exception& e) {
        fprintf(stderr,"iWinter: %s\n",e.what());return 1;
    }
}
