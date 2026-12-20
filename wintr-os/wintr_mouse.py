#!/usr/bin/python3 -I
"""Wintr Mouse. A GTK control panel for Logitech Signature Plus M750 L."""
import argparse
from copy import deepcopy
import math
from pathlib import Path
import subprocess
import sys
import threading
import time

sys.path.insert(0,str(Path(__file__).resolve().parent))
import wintr_mouse_access as access
import wintr_mouse_detect as detection
import wintr_mouse_hw as hw
import wintr_mouse_profiles as prefs

import gi
gi.require_version('Gtk','3.0')
gi.require_version('Gdk','3.0')
from gi.repository import Gdk, GLib, Gtk, Pango

STYLE = b"""
#wintr-mouse, #wintr-mouse headerbar {
  background:#101a29; color:#e9f2fc; border-color:#23364b; font-size:14px;
}
#wintr-mouse label { color:#e9f2fc; }
#wintr-mouse .heading {font-weight:700; font-size:23px;}
#wintr-mouse .title {font-weight:bold; font-size:16px;}
#wintr-mouse .small {font-size:13px; color:#aabed2;}
#wintr-mouse .hint {font-size:12px; color:#a6bad1;}
#wintr-mouse .eyebrow {color:#81e7d8; font-weight:bold; font-size:11px; letter-spacing:1.6px;}
#wintr-mouse .value {color:#7ee6d7; font-weight:bold; font-size:16px;}
#wintr-mouse .online {color:#80ead3; font-weight:bold; font-size:13px;}
#wintr-mouse .warning {color:#ffca93; font-size:13px;}
#wintr-mouse .box {background:#18283a; border:1px solid #263d53; border-radius:15px; padding:16px;}
#wintr-mouse .left {background:linear-gradient(155deg,#15454f,#142b40 52%,#18283a);
  border:1px solid #2a4b60; border-radius:16px; padding:18px;}
#wintr-mouse .tag {background:rgba(34,66,79,0.82);border-radius:8px;color:#c4e3eb;padding:6px 10px;font-size:12px;}
#wintr-mouse button {color:#e1edf9;background:#21374e;border:1px solid #304b64;
  border-radius:9px;min-height:26px;padding:4px 11px;box-shadow:none;text-shadow:none;}
#wintr-mouse button label {color:inherit;}
#wintr-mouse button:hover {background:#28465e;}
#wintr-mouse button:checked {background:#194c53;color:#99f5e1;border:1px solid #50cbb9; font-weight:bold;}
#wintr-mouse button.primary {font-weight:bold;background:#82ead5;color:#0b2831;
  border:1px solid #82ead5;padding:6px 18px;}
#wintr-mouse button.primary:hover {background:#95fbe3;}
#wintr-mouse button:disabled {background:#233449; color:#8799aa; border-color:#294158;}
#wintr-mouse button:focus {outline-color:#80efda;}
#wintr-mouse combobox button {min-width:132px;padding:2px 10px;}
#wintr-mouse scale {padding:8px 10px;}
#wintr-mouse scale trough {background:#30495f; border:none; min-height:6px;}
#wintr-mouse scale highlight {background:#6fe3ce;border:none;}
#wintr-mouse scale slider {background:#c9fff4;min-height:17px;min-width:17px;margin:-6px;
  box-shadow:0 1px 5px #051323;border:1px solid #52c3b4;}
#wintr-mouse switch {min-width:42px;min-height:22px;border-radius:20px;background:#345065;border:none;}
#wintr-mouse switch:checked {background:#53d8c0;}
#wintr-mouse switch slider {background:#e2f5fc;border-radius:20px;border:none;min-height:18px;min-width:18px;margin:2px;}
#wintr-mouse switch:checked slider {background:#103344;}
#wintr-mouse separator {background:#314559;min-height:1px;}
#wintr-mouse checkbutton {color:#afc2d5;}
#wintr-mouse checkbutton label {font-size:13px;}
"""


def styled(widget,cls):
    widget.get_style_context().add_class(cls)
    return widget


def box(space=8,row=False):
    return Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL if row else Gtk.Orientation.VERTICAL,spacing=space)


def label(text,cls='',wrap=False):
    w = Gtk.Label(label=text,xalign=0)
    if cls:
        styled(w,cls)
    if wrap:
        w.set_line_wrap(True)
        w.set_line_wrap_mode(Pango.WrapMode.WORD_CHAR)
        w.set_max_width_chars(32)
    return w


def button(text,callback):
    obj=Gtk.Button(label=text)
    obj.connect('clicked',lambda *_:callback())
    return obj


def row(text,control,cls=''):
    r=box(10,True)
    r.pack_start(label(text,cls),True,True,0)
    r.add(control)
    return r


def center(w):
    w.set_halign(Gtk.Align.CENTER)
    return w


class MouseView(Gtk.DrawingArea):
    """The numbered controls correspond to the four rows in the button card."""
    def __init__(self):
        super().__init__()
        self.set_size_request(225,242)
        self.highlight=None
        self.connect('draw',self.draw_mouse)

    def focus(self,index):
        self.highlight = index
        self.queue_draw()
        return False

    def draw_mouse(self,widget,c):
        import cairo
        c.translate(widget.get_allocated_width()/2,widget.get_allocated_height()/2)
        scale=min(widget.get_allocated_width()/230, widget.get_allocated_height()/266,1.24)
        c.scale(scale,scale)
        def fill(color):
            c.set_source_rgba(*color)
            c.fill()
        def circle(x,y,r):
            c.arc(x,y,r,0,2*math.pi)
        def pill(x,y,w,h,color):
            r=w/2
            c.arc(x+r,y+r,r,math.pi,2*math.pi)
            c.arc(x+r,y+h-r,r,0,math.pi)
            c.close_path()
            fill(color)
        def line(points,color,width=1):
            c.move_to(*points[0])
            for point in points[1:]:
                c.line_to(*point)
            c.set_source_rgba(*color)
            c.set_line_width(width)
            c.stroke()
        def body():
            c.move_to(0,-115)
            c.curve_to(56,-115,69,-79,65,-32)
            c.curve_to(62,-5,83,60,55,96)
            c.curve_to(37,122,-33,125,-56,96)
            c.curve_to(-80,65,-60,22,-64,-24)
            c.curve_to(-69,-80,-54,-115,0,-115)
            c.close_path()
        dark=(.05,.11,.17)
        teal=(.48,.93,.84)
        for radius in (85,104,123):
            circle(0,0,radius)
            c.set_source_rgba(.45,.87,.86,.10)
            c.set_line_width(1)
            c.stroke()
        for i in range(10,0,-1):
            c.save()
            c.translate(0,i*.7)
            c.scale(1+i*.012,1+i*.006)
            body()
            fill((0,.04,.08,.08))
            c.restore()
        body()
        fill((.06,.1,.15))
        c.save()
        c.scale(.965,.978)
        c.translate(0,-2)
        body()
        grad=cairo.LinearGradient(-60,-60,63,38)
        for v,r,g,b in [(0,.45,.53,.6),(.2,.34,.41,.49),(.7,.23,.29,.36),(1,.12,.17,.23)]:
            grad.add_color_stop_rgb(v,r,g,b)
        c.set_source(grad)
        c.fill_preserve()
        c.set_source_rgba(.81,.94,1,.25)
        c.stroke()
        c.restore()
        for side in (-1,1):
            line([(side*56,-67),(side*52,11),(side*59,64)],(.04,.09,.13,.5),1.2)
            for i in range(8):
                circle(side*57,12+i*5,1.1)
                fill((.09,.16,.21,.65))
        line([(0,-114),(0,-51)],dark,2)
        pill(-13,-90,26,82,dark)
        pill(-11,-88,22,78,(.16,.22,.28))
        pill(-9,-85,18,42,teal if self.highlight==3 else (.07,.10,.14))
        for i in range(9):
            line([(-6,-80+i*4),(6,-80+i*4)],(.41,.5,.56),1.3)
        pill(-7,-35,14,20,teal if self.highlight==4 else (.45,.52,.57))
        circle(0,1,2.4)
        fill(teal)
        for n,y in [(1,-7),(2,-39)]:
            pill(-69,y,9,27,dark)
            pill(-68,y+1,7,24,teal if self.highlight==n else (.51,.6,.67))
        c.select_font_face('Sans',cairo.FONT_SLANT_NORMAL,cairo.FONT_WEIGHT_BOLD)
        c.set_font_size(15)
        c.set_source_rgba(.81,.9,.98,.70)
        c.move_to(-15,78)
        c.show_text('logi')
        for n,x,y,tx,ty in [(1,-100,24,-65,5),(2,-100,-48,-65,-27),(3,92,-80,10,-67),(4,92,-18,8,-25)]:
            active=self.highlight==n
            col=teal if active else (.62,.85,.89)
            line([(tx,ty),((tx+x)/2,ty),(x,y)],col,1.5 if active else 1)
            circle(tx,ty,2)
            fill(col)
            circle(x,y,11)
            fill(col)
            c.set_source_rgb(*dark)
            c.set_font_size(12)
            c.move_to(x-4,y+4.5)
            c.show_text(str(n))
        return False


class Panel(Gtk.Window):
    def __init__(self,profile=None):
        super().__init__(title='Wintr · Мышь Logitech')
        self.set_name('wintr-mouse')
        self.set_icon_name('input-mouse')
        self.set_default_size(838,630)
        self.set_position(Gtk.WindowPosition.CENTER)
        self.connect('delete-event',self.closing)
        self.connect('destroy',self.destroyed)
        self.alive=True
        self.busy=False
        self.saving=False
        self.pending=profile
        self.data=prefs.load()
        self.stored=deepcopy(self.data) if prefs.STATE.exists() else None
        self.current=profile or self.data['active']
        self.live={}
        self.values=list(range(400,4001,100))
        self.working=deepcopy(self.data['profiles'])
        self.first=True
        self.edit=False

        shell=box(14)
        shell.set_border_width(18)
        viewport=Gtk.ScrolledWindow()
        viewport.set_policy(Gtk.PolicyType.NEVER,Gtk.PolicyType.AUTOMATIC)
        viewport.set_propagate_natural_height(True)
        viewport.set_max_content_height(685)
        viewport.add(shell)
        self.add(viewport)
        header=box(10,True)
        top=box(2)
        top.add(label('WINTR   /   УСТРОЙСТВА','eyebrow'))
        top.add(label('Мышь Logitech','heading'))
        header.pack_start(top,True,True,0)
        self.spinner=Gtk.Spinner()
        header.add(self.spinner)
        self.refresh=button('Обновить',self.scan)
        self.refresh.set_valign(Gtk.Align.CENTER)
        header.add(self.refresh)
        shell.add(header)
        content=box(14,True)
        self.content=content
        shell.pack_start(content,True,True,0)
        left=styled(box(10),'left')
        left.set_size_request(281,-1)
        content.add(left)
        left.add(center(label('Signature Plus M750 L','title')))
        self.connection=center(label('Поиск устройства…','small'))
        left.add(self.connection)
        self.mouse=MouseView()
        left.pack_start(self.mouse,True,True,0)
        stats=box(8,True)
        stats.set_homogeneous(True)
        self.battery=center(label('—','value'))
        self.sensor=center(label('—','value'))
        for title,stat in [('Батарейка',self.battery),('Текущий DPI',self.sensor)]:
            col=box(2)
            col.add(stat)
            col.add(center(label(title,'small')))
            stats.add(col)
        left.add(stats)
        left.add(Gtk.Separator())
        self.active=center(label('','tag'))
        left.add(self.active)
        self.restore=Gtk.CheckButton.new_with_label('Восстанавливать при входе')
        self.restore.set_tooltip_text('Применять сохранённый профиль при входе в Wintr. Постоянная фоновая служба не нужна.')
        self.restore.set_active(self.data['restore'])
        left.add(center(self.restore))
        self.access=button('Разрешить доступ',self.ask_access)
        left.add(self.access)
        self.bluetooth=button('Подключить по Bluetooth',self.open_bluetooth)
        left.add(self.bluetooth)
        right=box(12)
        content.pack_start(right,True,True,0)
        chooser=box(8,True)
        chooser.set_homogeneous(True)
        self.tabs={}
        for key,text in prefs.PROFILES.items():
            btn=Gtk.ToggleButton(label=text)
            btn.connect('clicked',lambda _b,k=key:self.select(k))
            chooser.add(btn)
            self.tabs[key]=btn
        right.add(chooser)
        resolution=styled(box(5),'box')
        self.dpi=label('','value')
        resolution.add(row('Чувствительность',self.dpi,'title'))
        self.slider=Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL,0,len(self.values)-1,1)
        self.slider.set_draw_value(False)
        self.slider.set_digits(0)
        self.slider.set_round_digits(0)
        self.slider.connect('value-changed',self.update_dpi)
        resolution.add(self.slider)
        bounds=box(0,True)
        self.low=label('400  ·  точнее','hint')
        self.high=label('быстрее  ·  4000','hint')
        bounds.add(self.low)
        bounds.pack_end(self.high,False,False,0)
        resolution.add(bounds)
        right.add(resolution)

        keys=styled(box(6),'box')
        keys.add(label('Назначение кнопок','title'))
        self.combos={}
        for i,(name,text) in enumerate([('back','Задняя боковая'),('forward','Передняя боковая'),
                                        ('middle','Нажатие колеса'),('dpi','Верхняя кнопка')],1):
            combo=Gtk.ComboBoxText()
            combo.set_size_request(202,-1)
            self.combos[name]=combo
            combo.connect('enter-notify-event',lambda *_,n=i:self.mouse.focus(n))
            combo.connect('leave-notify-event',lambda *_: self.mouse.focus(None))
            combo.connect('changed',self.edited)
            keys.add(row(str(i)+'   '+text,combo))
        right.add(keys)
        scroll=styled(box(5),'box')
        self.smooth=Gtk.Switch()
        self.smooth.set_valign(Gtk.Align.CENTER)
        self.smooth.set_active(self.data['smooth'])
        scroll.add(row('Плавная прокрутка',self.smooth,'title'))
        self.note=label('Для всех профилей. Изменения вступят в силу при следующем входе в GNOME.','small',True)
        scroll.add(self.note)
        right.add(scroll)
        bottom=box(8,True)
        self.status=label('Читаю настройки мыши…','small',True)
        self.status.set_max_width_chars(47)
        bottom.pack_start(self.status,True,True,0)
        self.reset=button('Исходные',self.revert)
        self.reset.set_tooltip_text('Загрузить исходные кнопки и DPI. Для записи нажми «Применить».')
        bottom.add(self.reset)
        self.save=styled(button('Применить',self.commit),'primary')
        bottom.add(self.save)
        shell.add(bottom)
        self.load_profile()
        self.show_all()
        self.access.hide()
        self.bluetooth.hide()
        self.scan()
        self.timer=GLib.timeout_add_seconds(45,self.poll)

    def closing(self,*_):
        if self.saving:
            self.notice('Дождись завершения записи на мышь.')
        return self.saving

    def destroyed(self,*_):
        self.alive=False
        GLib.source_remove(self.timer)
        if Gtk.main_level():
            Gtk.main_quit()

    def notice(self,text,warning=False):
        self.status.set_text(text)
        ctx=self.status.get_style_context()
        (ctx.add_class if warning else ctx.remove_class)('warning')

    def edited(self,*_):
        if not self.loading:
            self.edit=True

    def update_dpi(self,*_):
        self.dpi.set_text(str(self.values[round(self.slider.get_value())])+' DPI')
        self.edited()

    def capture(self):
        return dict(dpi=self.values[round(self.slider.get_value())],
                    buttons={key:combo.get_active_id() for key,combo in self.combos.items()})

    def select(self,name):
        if self.loading:
            return
        self.working[self.current]=self.capture()
        self.current=name
        self.load_profile()
        self.edit=True
        self.notice('Профиль «'+prefs.PROFILES[name]+'». Нажми «Применить», чтобы переключиться.')

    def load_profile(self):
        self.loading=True
        for key,btn in self.tabs.items():
            btn.set_active(key==self.current)
        p=self.working[self.current]
        vals=self.live.get('choices') or list(range(400,4001,100))
        self.slider.set_range(0,len(vals)-1)
        self.values=vals
        self.low.set_text(str(vals[0])+'  ·  точнее')
        self.high.set_text('быстрее  ·  '+str(vals[-1]))
        self.slider.set_value(min(range(len(vals)),key=lambda i:abs(vals[i]-p['dpi'])))
        self.update_dpi()
        for k,combo in self.combos.items():
            combo.remove_all()
            choices=self.live.get('buttons',{}).get(k)
            options=list(choices or prefs.OPTIONS[k])
            if k in ('back','forward') and 'middle' not in options:
                options.append('middle')
            for item in options:
                text=prefs.ACTIONS[item]
                if k in ('back','forward') and item=='middle':
                    text+=' · Wintr'
                combo.append(item,text)
            combo.set_active_id(p['buttons'][k] if p['buttons'][k] in options else k)
            combo.set_sensitive(not self.live.get('state')=='ok' or bool(choices))
        self.loading=False

    def revert(self):
        self.working[self.current]=deepcopy(self.data.get('original') or prefs.preset(self.current))
        self.load_profile()
        self.edit=True
        self.notice('Исходные настройки выбраны. Нажми «Применить» для записи.')

    def open_bluetooth(self):
        try:
            subprocess.Popen(['/usr/bin/gnome-control-center','bluetooth'])
        except OSError:
            self.notice('Открой Bluetooth в настройках рабочего стола.',True)

    def ask_access(self):
        dialog=Gtk.MessageDialog(transient_for=self,modal=True,buttons=Gtk.ButtonsType.OK_CANCEL,
                                 text='Разрешить управление мышью Logitech?')
        dialog.format_secondary_text('Для доступа к DPI и кнопкам Wintr добавит правило udev для M750 по Bluetooth и управляющего интерфейса приёмника Logi Bolt. Потребуется подтверждение администратора.')
        response=dialog.run()
        dialog.destroy()
        if response==Gtk.ResponseType.OK:
            self.job(access.request,lambda r: self.scan() if not r.returncode else self.notice('Разрешение не выдано.',True),True)

    def job(self,func,success,writing=False):
        if self.busy:
            return
        self.busy=True
        self.saving=writing
        self.spinner.start()
        self.refresh.set_sensitive(False)
        self.content.set_sensitive(not writing and not self.first)
        self.reset.set_sensitive(not writing and not self.first)
        self.save.set_sensitive(False)
        def finish(result,error):
            if not self.alive:
                return False
            self.busy=self.saving=False
            self.spinner.stop()
            for item in (self.refresh,self.content,self.reset,self.save):
                item.set_sensitive(True)
            if error:
                self.notice(error,True)
            else:
                success(result)
            return False
        def worker():
            try:
                result=func()
            except Exception as exc:
                msg=str(exc) if isinstance(exc,ValueError) else 'Не удалось завершить действие. Проверь подключение и доступ.'
                GLib.idle_add(finish,None,msg)
            else:
                GLib.idle_add(finish,result,None)
        threading.Thread(target=worker,daemon=not writing).start()

    def poll(self):
        if self.alive and not self.busy and self.is_active():
            self.scan(True)
        return self.alive

    def scan(self,quiet=False):
        def check():
            status=detection.detect()
            result=hw.probe()
            return status,result
        def done(pair):
            status,live=pair
            previous=self.live
            self.info=status
            self.present(live)
            if not self.edit and self.data['original'] is None and live['state']=='ok' and self.stored is None:
                self.data=prefs.initial(live,status.bolt)
                self.working=deepcopy(self.data['profiles'])
            if self.first or previous.get('buttons')!=live['buttons'] or previous.get('choices')!=live['choices']:
                if self.edit:
                    self.working[self.current]=self.capture()
                self.load_profile()
            self.first=False
            if self.pending:
                self.pending=None
                self.commit()
            elif not quiet or previous.get('state')!=live['state']:
                if live['state']=='ok':
                    self.notice('DPI и кнопки меняются сразу. Для действий с пометкой «Wintr» нужен повторный вход.')
                else:
                    self.notice(live['message'],True)
        self.job(check,done)

    def present(self,live):
        self.live=live
        connected=live['state']=='ok'
        s=self.info
        name=s.connection or ('Logi Bolt' if s.bolt else 'Bluetooth')
        self.connection.set_text(('●  '+name+'   ·   Подключена') if connected or s.connected else
                                 ('Logi Bolt   ·   Нет ответа' if s.bolt else 'Нет подключения'))
        self.connection.set_name('mouse-state')
        ctx=self.connection.get_style_context()
        (ctx.add_class if connected else ctx.remove_class)('online')
        self.sensor.set_text(str(live['dpi']) if live.get('dpi') else '—')
        self.battery.set_text(live.get('battery') or s.battery)
        self.access.set_visible(live['state']=='access')
        self.bluetooth.set_visible(not connected and not s.connected)
        active=self.data['profiles'][self.data['active']]
        try:
            exact=connected and live.get('dpi')==active['dpi'] and all(
                live['mapped'].get(k)==v for k,v in prefs.hardware_buttons(active,live['buttons']).items())
        except ValueError:
            exact=False
        self.active.set_text(('На мыши   ·   ' if exact else 'Сохранён   ·   ')+prefs.PROFILES[self.data['active']])
        self.save.set_label('Применить' if connected else 'Сохранить')

    def commit(self):
        if self.busy:
            return
        profile=self.current
        data=deepcopy(self.data)
        data['profiles'][profile]=self.capture()
        data['smooth']=self.smooth.get_active()
        data['restore']=self.restore.get_active()
        online=self.live.get('state')=='ok'
        if online:
            data['bolt']=bool(self.info.bolt)
            data['active']=profile
        try:
            data=prefs.validate(data)
        except ValueError as exc:
            self.notice(str(exc),True)
            return
        self.notice('Применяю настройки…' if online else 'Сохраняю профиль…')
        def write():
            if online:
                return prefs.apply(data,hw,self.stored)
            with prefs.locked():
                return None,prefs.commit(prefs.prepare(data,self.stored))
        def done(pair):
            result,changed=pair
            self.data=prefs.load()
            self.stored=deepcopy(self.data)
            self.working[profile]=deepcopy(self.data['profiles'][profile])
            self.edit=False
            if result:
                self.present(result)
                msg='Профиль «'+prefs.PROFILES[profile]+'» применён. Мышь подтвердила настройки.'
            else:
                msg='Профиль сохранён. Подключи мышь и нажми «Применить».'
            if changed:
                msg+=' Перезайди в GNOME для настроек Wintr.'
            self.notice(msg)
        self.job(write,done,True)


def main():
    parser=argparse.ArgumentParser(description='Wintr · Мышь Logitech')
    actions=parser.add_mutually_exclusive_group()
    actions.add_argument('--profile',choices=tuple(prefs.PROFILES))
    actions.add_argument('--restore',action='store_true')
    actions.add_argument('--status',action='store_true')
    actions.add_argument('--remove-access',action='store_true')
    args=parser.parse_args()
    if args.remove_access:
        return access.request(remove=True).returncode
    if args.status:
        state=hw.probe()
        print(state['message'])
        if state['state']=='ok':
            print('Батарейка',state['battery'] or '—','·',state['dpi'] or '—','DPI')
            return 0
        return 1
    if args.restore:
        cfg=prefs.load()
        if cfg['restore']:
            for delay in (3,10,20):
                time.sleep(delay)
                try:
                    prefs.apply(cfg,hw,cfg,login=True)
                    return 0
                except (ValueError,OSError):
                    continue
            return 1
        return 0
    if not Gtk.init_check()[0]:
        raise ValueError('Открой панель в графическом сеансе Wintr.')
    css=Gtk.CssProvider()
    css.load_from_data(STYLE)
    Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(),css,Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
    win=Panel(args.profile)
    Gtk.main()
    return 0


if __name__=='__main__':
    try:
        sys.exit(main())
    except (ValueError,OSError,subprocess.SubprocessError) as exc:
        sys.exit(str(exc))
