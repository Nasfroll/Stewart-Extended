import pathlib, tkinter as tk, threading, queue, contextlib, io
from tkinter import ttk, filedialog, messagebox
from ho_characters import run

class Window(tk.Tk):
    def __init__(self):
        super().__init__();self.title('Stewart Extended - HO Character Exporter');self.geometry('790x520');self.paths=[];self.q=queue.Queue()
        self.inp=tk.StringVar(value='Выберите файлы .ho или папку');self.out=tk.StringVar(value=str(pathlib.Path.home()/'HO_export'));self.match=tk.StringVar(value='Lois_Rig_Geo');self.all=tk.BooleanVar();self.raw=tk.BooleanVar(value=True)
        f=ttk.Frame(self,padding=12);f.pack(fill='both',expand=True);f.columnconfigure(0,weight=1);f.rowconfigure(8,weight=1)
        ttk.Label(f,text='Family Guy: Back to the Multiverse — HO → GLB').grid(row=0,column=0,columnspan=3,sticky='w',pady=5)
        ttk.Label(f,textvariable=self.inp,wraplength=650).grid(row=1,column=0,sticky='w');ttk.Button(f,text='Файлы HO',command=self.files).grid(row=1,column=1);ttk.Button(f,text='Папка',command=self.folder).grid(row=1,column=2)
        ttk.Entry(f,textvariable=self.out).grid(row=2,column=0,columnspan=2,sticky='ew',pady=8);ttk.Button(f,text='Куда сохранить',command=self.destination).grid(row=2,column=2)
        ttk.Label(f,text='Фильтр имени (Lois, Peter, Meg...)').grid(row=3,column=0,sticky='w');ttk.Entry(f,textvariable=self.match).grid(row=4,column=0,sticky='ew');ttk.Checkbutton(f,text='Все модели',variable=self.all).grid(row=4,column=1,columnspan=2,sticky='w')
        ttk.Checkbutton(f,text='Извлечь исходные блоки анимаций (.bin)',variable=self.raw).grid(row=5,column=0,columnspan=3,sticky='w',pady=6)
        self.btn=ttk.Button(f,text='Экспорт GLB',command=lambda:self.start(False));self.btn.grid(row=6,column=0,sticky='ew');self.inv=ttk.Button(f,text='Только каталог',command=lambda:self.start(True));self.inv.grid(row=6,column=1,columnspan=2,sticky='ew')
        ttk.Label(f,text='Экспериментальная версия: анимации пока не декодируются.').grid(row=7,column=0,columnspan=3,sticky='w',pady=5)
        self.log=tk.Text(f,height=12,wrap='word');self.log.grid(row=8,column=0,columnspan=3,sticky='nsew');self.after(100,self.poll)
    def files(self):
        x=filedialog.askopenfilenames(filetypes=[('HO archives','*.ho')]);
        if x:self.paths=[pathlib.Path(p) for p in x];self.inp.set(f'Выбрано файлов: {len(x)}')
    def folder(self):
        x=filedialog.askdirectory();
        if x:self.paths=sorted(pathlib.Path(x).rglob('*.ho'));self.inp.set(f'{x} — {len(self.paths)} файлов')
    def destination(self):
        x=filedialog.askdirectory();
        if x:self.out.set(x)
    def start(self,inventory):
        if not self.paths:return messagebox.showerror('Ошибка','Выберите архивы HO')
        if not inventory and not self.all.get() and not self.match.get().strip():return messagebox.showerror('Ошибка','Укажите фильтр или выберите Все модели')
        paths=list(self.paths);out=pathlib.Path(self.out.get());pattern=None if inventory else '' if self.all.get() else self.match.get().strip();raw=self.raw.get() and not inventory
        self.btn.state(['disabled']);self.inv.state(['disabled']);self.log.delete('1.0','end');self.log.insert('end','Обработка...\n')
        q=self.q
        class Log(io.TextIOBase):
            def write(self,s):q.put(('log',s));return len(s)
            def flush(self):pass
        def worker():
            try:
                with contextlib.redirect_stdout(Log()):r=run(paths,out,pattern,raw)
                q.put(('log',f'\nГотово: {out}\nУспешных моделей: {sum("parts" in x for x in r)}\nСм. inventory.json и export_summary.json.\n'))
            except Exception as e:q.put(('log',f'\nОшибка: {e}\n'))
            finally:q.put(('done',''))
        threading.Thread(target=worker,daemon=True).start()
    def poll(self):
        try:
            while True:
                t,s=self.q.get_nowait()
                if t=='done':self.btn.state(['!disabled']);self.inv.state(['!disabled'])
                else:self.log.insert('end',s);self.log.see('end')
        except queue.Empty:pass
        self.after(100,self.poll)
if __name__=='__main__':Window().mainloop()
