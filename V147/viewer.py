def show(path):
    print('DXR:',path,flush=True)
    from PIL import Image,ImageTk
    import tkinter as tk
    root=tk.Tk()
    root.title('EDPT V14.7 | DXR | '+str(path))
    with Image.open(path) as src:
        im=src.convert('RGB')
    im.thumbnail((int(root.winfo_screenwidth()*.92),int(root.winfo_screenheight()*.85)))
    photo=ImageTk.PhotoImage(im)
    tk.Label(root,image=photo,borderwidth=0).pack()
    root.bind('<Escape>',lambda e:root.destroy())
    root.attributes('-topmost',True)
    root.after(1600,lambda:root.attributes('-topmost',False))
    root.lift()
    root.mainloop()
