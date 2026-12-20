"""Simulate libinput Lua API v1 without opening any real input device."""
from pathlib import Path
import shutil
import subprocess
import unittest

LUA = shutil.which('lua5.4') or shutil.which('lua')
PLUGIN = Path(__file__).with_name('wintr_mouse.lua')

MOCK = r"""
local E = {BUS_USB=3, BUS_BLUETOOTH=5, REL_X=0x20000, REL_Y=0x20001,
    REL_WHEEL=0x20008, REL_WHEEL_HI_RES=0x2000b, REL_HWHEEL=0x20006,
    KEY_A=0x1001e, BTN_LEFT=0x10110, BTN_RIGHT=0x10111, BTN_MIDDLE=0x10112,
    BTN_SIDE=0x10113, BTN_EXTRA=0x10114, BTN_FORWARD=0x10115, BTN_BACK=0x10116}
local lo,hi = E.REL_WHEEL,E.REL_WHEEL_HI_RES
local side,extra,middle = E.BTN_SIDE,E.BTN_EXTRA,E.BTN_MIDDLE
local L = {handlers={}, elapsed=0, armed=false}
function L:register(v)
    assert(not self.version and #v==1 and v[1]==1)
    self.version=1
    return 1
end
function L:connect(name,fn)
    assert(self.version==1 and not self.handlers[name])
    self.handlers[name]=fn
end
function L:timer_set_relative(usec)
    assert(self.handlers['timer-expired'] and not self.armed and usec==8000)
    self.armed=true
end
function L:timer_cancel() self.armed=false end
local function tick()
    assert(L.armed)
    L.armed=false
    L.elapsed=L.elapsed+8000
    L.handlers['timer-expired'](L.elapsed)
end
local function drain()
    local n=0
    while L.armed do tick() n=n+1 assert(n<=7) end
end
local function mouse()
    local d = {attrs={vid=0x046d, pid=0xb02c, bustype=E.BUS_BLUETOOTH},
        label='Logitech Signature Plus M750', props={ID_INPUT_MOUSE=true}, handlers={},
        caps={[lo]=true,[hi]=true,[E.REL_X]=true,[E.REL_Y]=true,[E.BTN_LEFT]=true,
              [E.BTN_RIGHT]=true,[side]=true,[extra]=true,[middle]=true},
        sent={},active=true,disabled={}}
    function d:info() return self.attrs end
    function d:usages() return self.caps end
    function d:udev_properties() return self.props end
    function d:name() return self.label end
    function d:enable_evdev_usage(id) self.caps[id]=true end
    function d:disable_feature(name) self.disabled[name]=true end
    function d:connect(name,fn) self.handlers[name]=fn end
    function d:append_frame(f)
        assert(self.active and #f>0)
        self.sent[#self.sent+1]=f
    end
    function d:frame(...)
        assert(self.active)
        local f={}
        for i=1,select('#',...),2 do
            f[#f+1]={usage=select(i,...),value=select(i+1,...)}
        end
        local result = self.handlers['evdev-frame'](self,f,L.elapsed)
        self.sent[#self.sent+1]=result or f
        return result
    end
    function d:sum(code)
        local total=0
        for _,f in ipairs(self.sent) do
            for _,e in ipairs(f) do if e.usage==code then total=total+e.value end end
        end
        return total
    end
    function d:remove()
        self.active=false
        self.handlers['device-removed'](self)
    end
    return d
end
local function add(d)
    d=d or mouse()
    L.handlers['new-evdev-device'](d)
    return d
end
local function ignored(d)
    add(d)
    assert(not next(d.handlers) and not next(d.disabled))
end
local function check(f,...)
    assert(f and #f*2==select('#',...))
    for i,e in ipairs(f) do
        assert(e.usage==select(2*i-1,...) and e.value==select(2*i,...))
    end
end
local api={libinput=L,evdev=E,math=math,table=table,string=string,ipairs=ipairs,
    pairs=pairs,next=next,tonumber=tonumber,tostring=tostring,type=type,assert=assert}
"""


@unittest.skipUnless(LUA,'Lua 5.4 or newer is required')
class MouseLua(unittest.TestCase):
    def simulate(self,body,smooth=True,back='back',forward='forward',bolt=None):
        prefix = f'local smooth={str(smooth).lower()} local back="{back}" local forward="{forward}"\n'
        if bolt is not None:
            prefix += f'local bolt={str(bolt).lower()}\n'
        src = prefix + PLUGIN.read_text()
        test = MOCK + '\nassert(load([====[' + src + ']====], "Wintr", "t", api))()\n' + body
        proc = subprocess.run([LUA,'-E','-'],input=test,text=True,capture_output=True,timeout=5)
        self.assertEqual(proc.returncode,0,proc.stderr)

    def test_device_filter(self):
        self.simulate("""
        local d=mouse() d.attrs.vid=123 ignored(d)
        d=mouse() d.attrs.bustype=6 ignored(d)
        for _,name in ipairs({'Logitech USB Receiver Mouse','Bolt','M7500','M750S','XM750','M650'}) do
            d=mouse() d.attrs.pid=0xc52b d.label=name ignored(d)
        end
        for _,key in ipairs({E.REL_X,E.REL_Y,E.BTN_LEFT,E.BTN_RIGHT}) do
            d=mouse() d.caps[key]=nil ignored(d)
        end
        d=mouse() d.caps[hi]=nil d.caps[lo]=nil ignored(d)
        d=mouse() d.props.ID_INPUT_KEYBOARD=true ignored(d)
        d=mouse() d.caps[E.KEY_A]=true ignored(d)
        d=mouse() d.props.ID_INPUT_MOUSE=nil ignored(d)
        d=mouse() d.label='Unspecified' assert(add(d).handlers['evdev-frame'])
        for _,name in ipairs({'Logi M750','M750 L','Logitech Signature Plus M750L Mouse'}) do
            d=mouse() d.attrs.pid=0xc52b d.attrs.bustype=E.BUS_USB d.label=name
            assert(add(d).handlers['evdev-frame'])
        end
        """)

    def test_bolt_mouse_interface_opt_in(self):
        # Captured capability masks only, never open any device in these tests.
        fixture = """
        local function receiver()
            local d=mouse()
            d.attrs={vid=0x046d,pid=0xc548,bustype=E.BUS_USB}
            d.label='Logitech USB Receiver Mouse'
            d.props={ID_INPUT_MOUSE="1"}
            d.caps={}
            for i=0,31 do
                if 0x1943 & (1 << i) ~= 0 then d.caps[0x20000+i]=true end
                if 0xffff0000 & (1 << i) ~= 0 then d.caps[0x10100+i]=true end
            end
            return d
        end
        """
        for enabled in (False,None):
            self.simulate(fixture+"ignored(receiver())",bolt=enabled)
        self.simulate(fixture+"""
        local d=receiver() d.attrs.vid=0x1234 ignored(d)
        d=receiver() d.attrs.pid=0xc52b ignored(d)
        d=receiver() d.attrs.bustype=E.BUS_BLUETOOTH ignored(d)
        d=receiver() d.label='Logitech USB Receiver' ignored(d)
        d=receiver() d.props.ID_INPUT_KEYBOARD='1' ignored(d)
        d=receiver() d.label='Logitech USB Receiver Keyboard' ignored(d)
        d=receiver() d.caps[lo]=nil d.caps[hi]=nil ignored(d)
        d=receiver() d.caps[E.REL_X]=nil ignored(d)
        d=receiver() d.caps[E.BTN_RIGHT]=nil ignored(d)
        d=add(receiver())
        check(d:frame(side,1,lo,1,hi,120),middle,1,hi,15)
        drain()
        assert(d:sum(hi)==120 and d:sum(lo)==1)
        check(d:frame(side,0),middle,0)
        """,back="middle",bolt=True)

    def test_low_and_high_codes_count_once(self):
        self.simulate("""
        local d=add()
        assert(d.disabled['wheel-debouncing'])
        check(d:frame(lo,1,hi,120),hi,15)
        drain()
        assert(#d.sent==8 and L.elapsed==56000 and d:sum(hi)==120 and d:sum(lo)==1)
        check(d.sent[8],hi,15,lo,1)
        check(d:frame(hi,-120,lo,-1),hi,-15)
        drain()
        check(d.sent[16],hi,-15,lo,-1)
        assert(d:sum(hi)==0 and d:sum(lo)==0)
        """)

    def test_capabilities_and_fractional_detents(self):
        self.simulate("""
        local d=mouse() d.caps[hi]=nil add(d) assert(d.caps[hi])
        d:frame(lo,-3) drain() assert(d:sum(hi)==-360 and d:sum(lo)==-3)
        d=mouse() d.caps[lo]=nil add(d) assert(d.caps[lo])
        for _,v in ipairs({1,7,9,38,64}) do d:frame(hi,-v) drain() end
        assert(d:sum(hi)==-119 and d:sum(lo)==0)
        d:frame(hi,-1) drain() assert(d:sum(hi)==-120 and d:sum(lo)==-1)
        """)

    def test_bursts_and_direction_reversal(self):
        self.simulate("""
        local d=add()
        local total=0
        for i=1,200 do
            local delta=(i*17)%321-160
            d:frame(hi,delta)
            total=total+delta
            if i%4==0 and L.armed then tick() end
        end
        drain()
        assert(d:sum(hi)==total and math.abs(total-120*d:sum(lo))<120)
        """)

    def test_remove_and_independent_mice(self):
        self.simulate("""
        local a,b=add(),add()
        a:frame(lo,1) b:frame(lo,-1) tick() a:remove() drain()
        assert(#a.sent==2 and b:sum(hi)==-120 and b:sum(lo)==-1)
        b:frame(lo,1) b:remove() assert(not L.armed)
        """)

    def test_pass_through(self):
        self.simulate("""
        local d=add()
        assert(d:frame(E.REL_X,2,E.REL_HWHEEL,-1,side,1)==nil)
        check(d:frame(E.REL_X,2,lo,1,E.BTN_LEFT,1,E.REL_HWHEEL,-1),
              E.REL_X,2,E.BTN_LEFT,1,E.REL_HWHEEL,-1,hi,15)
        """)
        self.simulate("ignored(mouse())",False)
        self.simulate("ignored(mouse())",False,'unknown','unknown')

    def test_swap_and_legacy_buttons(self):
        self.simulate("""
        local d=add()
        assert(not next(d.disabled) and not L.handlers['timer-expired'])
        check(d:frame(side,1,extra,1),extra,1,side,1)
        check(d:frame(extra,0,side,0),side,0,extra,0)
        assert(d:frame(lo,1,hi,120)==nil)
        d=mouse() d.caps[side]=nil d.caps[extra]=nil
        d.caps[E.BTN_FORWARD]=true d.caps[E.BTN_BACK]=true add(d)
        check(d:frame(E.BTN_BACK,1,E.BTN_BACK,0),E.BTN_FORWARD,1,E.BTN_FORWARD,0)
        """,False,'forward','back')

    def test_no_stuck_shared_button(self):
        self.simulate("""
        local d=add()
        check(d:frame(side,1),middle,1)
        check(d:frame(side,1,side,2,extra,1,middle,1))
        check(d:frame(side,0,side,0,middle,0))
        check(d:frame(extra,0),middle,0)
        check(d:frame(middle,1,side,1,middle,0,side,0),middle,1,middle,0)
        d=mouse() d.caps[middle]=nil add(d) assert(d.caps[middle])
        check(d:frame(side,1,side,0),middle,1,middle,0)
        """,True,'middle','middle')


if __name__ == '__main__':
    unittest.main()
