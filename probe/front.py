import tkinter as tk, sys
r = tk.Tk(); r.title(sys.argv[1]); r.geometry('300x200+20+20'); e = tk.Entry(r); e.pack(); e.focus_force()
r.after(30000, r.destroy); r.mainloop()
