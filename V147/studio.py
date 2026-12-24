import tkinter as tk
from PIL import ImageTk, Image
from datetime import datetime

def run(step,display,out,passes,ev,has_mesh,fill,air,daylight,test=False):
    root=tk.Tk()
    if test:root.withdraw()
    root.title('EDPT   /   V14.7    +    '+out.parent.name)
    root.configure(bg='#101318')
    bar=tk.Frame(root,bg='#101318')
    bar.pack(fill='x',pady=8)
    view=tk.Label(root,bg='black',cursor='crosshair',bd=0)
    view.pack()
    status=tk.Label(root,bg='#101318',fg='#d6dbe2',font=('Consolas',11))
    status.pack(pady=8)
    opts=[True,1 if has_mesh else 0,True,True,True,True,True,fill,air,daylight]
    light=[-.6,.8]
    exposure=0
    count=0
    current=None
    raw=None
    buttons=[]
    def button(name,fn):
        b=tk.Button(bar,text=name,command=fn,bg='#242932',fg='#ffac51',relief='flat',padx=4)
        b.pack(side='left',padx=4)
        return b
    def repaint():
        nonlocal current
        if raw is None:return
        current=display(raw,exposure) if opts[0] else raw.convert('RGB')
        pic=current.copy()
        pic.thumbnail((root.winfo_screenwidth()-60,root.winfo_screenheight()-190),Image.Resampling.LANCZOS)
        view.photo=ImageTk.PhotoImage(pic)
        view.configure(image=view.photo)
        status.configure(text=f'DXR   {count}/{passes}   |   {12*count} Samples/Pixel   |   EV {ev+exposure:+.2f}   |   GPU {ms:.2f} ms   |   Maus ziehen = Licht   /   Rad = EV')
    def tick():
        nonlocal count,raw,ms
        if count<passes:
            raw,ms=step(count,exposure,*light,*opts[1:])
            count+=1
            repaint()
            if test and count==passes:root.destroy();return
        root.after(16 if count<passes else 60,tick)
    ms=0
    def reset():
        nonlocal count
        count=0
    def toggle(i):
        opts[i]=(opts[i]+1)%3 if i==1 else not opts[i]
        buttons[i].configure(fg='#ffac51' if opts[i] else '#9299a3',text=names[i]+(f' {opts[i]}×' if i==1 and opts[i] else ' AN' if opts[i] else ' AUS'))
        if i:reset()
        elif count:repaint()
    def move(e):
        if not opts[7]:toggle(7)
        light[:]=[2*e.x/view.winfo_width()-1,1-2*e.y/view.winfo_height()]
        reset()
    def adjust(delta):
        nonlocal exposure
        exposure=max(-6-ev,min(6-ev,exposure+delta))
        reset()
    def default():
        light[:]=[-.6,.8]
        if opts[7]!=fill:toggle(7)
        adjust(-exposure)
    def save():
        if current is None or not count:return
        path=out/datetime.now().strftime('studio-%Y%m%d-%H%M%S-%f.png')
        current.save(path)
        root.title('EDPT V14.7   /   '+str(path))
    names=['HUD','Mesh-Schatten','2. Reflex','HUD-Licht','Lichtpass','Lampen','Spots','Zusatzlicht','Atmosphäre','Sonne']
    for i in range(10):
        buttons.append(button(names[i]+(f' {opts[i]}×' if i==1 and opts[i] else ' AN' if opts[i] else ' AUS'),lambda i=i:toggle(i)))
    if not has_mesh:buttons[1].configure(state='disabled')
    button('EV -',lambda:adjust(-.25))
    button('EV +',lambda:adjust(.25))
    button('Licht Reset',default)
    button('PNG speichern',save)
    view.bind('<Button-1>',move)
    view.bind('<B1-Motion>',move)
    root.bind('<MouseWheel>',lambda e:adjust(.25 if e.delta>0 else -.25))
    root.bind('<Escape>',lambda e:root.destroy())
    root.after(10,tick)
    root.mainloop()
    if test:assert count==passes
