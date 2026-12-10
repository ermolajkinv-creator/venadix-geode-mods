from pathlib import Path
import tarfile,re,json,collections
def parse(s):
 return {g[0].strip('%'):g[1:] for seg in s.strip().split('\n\n') if (g:=seg.splitlines())}
def name(s): return re.split(r'[=<>]',s)[0]
existing={}; installed={}
for p in Path('stockroot/var/lib/pacman/local').glob('*/desc'):
 d=parse(p.read_text());n=d['NAME'][0];installed[n]=d['VERSION'][0]
 for k in [n]+[name(x) for x in d.get('PROVIDES',[])]:existing[k]=n
repos={};providers={}
for repo in ['core','extra']:
 with tarfile.open(repo+'.db') as db:
  for ent in db:
   if not ent.name.endswith('/desc'): continue
   d=parse(db.extractfile(ent).read().decode()); n=d['NAME'][0];repos[n]=(repo,d)
   for pv in d.get('PROVIDES',[]):providers.setdefault(name(pv),[]).append(n)
wanted='wine waydroid scrcpy android-tools docker docker-compose freerdp flatpak libreoffice-fresh vlc vlc-plugins-all ark kdialog unzip fuse2 zenity qemu-desktop qemu-img libreoffice-fresh-ru wine-mono wine-gecko'.split()
wanted += ('''hyprland xdg-desktop-portal-hyprland waybar fuzzel kitty mako swaybg grim slurp playerctl brightnessctl
gnome-shell gnome-session gnome-control-center nautilus gnome-terminal
xfce4-session xfwm4 xfce4-panel xfdesktop thunar xfce4-settings xfce4-terminal
cinnamon cinnamon-session nemo
mate-session-manager mate-panel marco caja mate-settings-daemon mate-control-center
lxqt-session lxqt-panel lxqt-config pcmanfm-qt lxqt-wayland-session labwc openbox
lxde-common lxsession lxpanel pcmanfm lxappearance
budgie-desktop budgie-session budgie-control-center
enlightenment terminology
cosmic-session cosmic-comp cosmic-panel cosmic-launcher cosmic-files cosmic-settings cosmic-settings-daemon cosmic-app-library cosmic-applets cosmic-randr cosmic-bg cosmic-workspaces cosmic-osd cosmic-notifications cosmic-greeter
pantheon-session gala wingpanel pantheon-dock pantheon-applications-menu
sugar sugar-artwork gnome-flashback phosh plasma-mobile
sway swaylock niri i3-wm i3status i3lock awesome bspwm sxhkd qtile fluxbox icewm wayfire wf-shell dbus-broker xorg-server xorg-xinit sddm
vulkan-intel vulkan-radeon plasma-workspace plasma-desktop firefox dolphin kate ffmpeg ggml-vulkan llama-cpp whisper-cpp tesseract tesseract-data-rus tesseract-data-eng ollama''').split()
from pathlib import Path
Path('wanted.txt').write_text('\n'.join(dict.fromkeys(wanted))+'\n')
q=wanted[:];out={};uncertain=set()
while q:
 spec=q.pop(0);n=name(spec)
 if n in existing:
  if re.search('[=<>]',spec): uncertain.add((spec,existing[n],installed[existing[n]]))
  continue
 if n in out:continue
 if n not in repos:
  if n not in providers: raise ValueError('missing '+spec)
  q.append(providers[n][0]);continue
 repo,d=repos[n];fn=d['FILENAME'][0];out[n]=dict(n=n,file=fn,url='https://archive.archlinux.org/repos/2026/11/22/'+repo+'/os/x86_64/'+fn,sha=d['SHA256SUM'][0],size=int(d['CSIZE'][0]),sig=d.get('PGPSIG',[''])[0])
 q+=d.get('DEPENDS',[])
print(len(out),sum(x['size'] for x in out.values())//2**20,'MiB');print('version dependencies:', sorted(uncertain)[:90])
print('big packages',[(p['n'],p['size']//2**20) for p in sorted(out.values(),key=lambda x:-x['size'])[:20]])
Path('packages-lock.json').write_text(json.dumps(list(out.values())))
