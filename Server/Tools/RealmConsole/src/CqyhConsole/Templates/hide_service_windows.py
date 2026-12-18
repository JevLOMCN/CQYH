"""Hide only identity-verified windows of services belonging to this runtime."""
import ctypes as c, json, pathlib, time
import control

root=pathlib.Path(__file__).resolve().parent
k=c.WinDLL('kernel32',use_last_error=True)
u=c.WinDLL('user32',use_last_error=True)
k.AttachConsole.argtypes=[c.c_uint];k.GetConsoleWindow.restype=c.c_void_p
u.ShowWindow.argtypes=[c.c_void_p,c.c_int]
callback_type=c.WINFUNCTYPE(c.c_bool,c.c_void_p,c.c_void_p)
u.EnumWindows.argtypes=[callback_type,c.c_void_p]
u.GetWindowThreadProcessId.argtypes=[c.c_void_p,c.POINTER(c.c_ulong)]
def records():
    out=list(control.load().get('processes',{}).values())
    path=root/'ws-account-process.json'
    if path.exists():
        try:out.append(json.loads(path.read_text(encoding='utf-8-sig')))
        except (ValueError,OSError):pass
    return out
def hide(record):
    pid=record.get('pid');expected=record.get('identity')
    if not pid or not expected:return
    current=control.identity(pid)
    if current!=expected:return
    try:pathlib.Path(current['path']).resolve().relative_to(root)
    except ValueError:return
    @callback_type
    def visit(hwnd,param):
        owner=c.c_ulong();u.GetWindowThreadProcessId(hwnd,c.byref(owner))
        if owner.value==pid:u.ShowWindow(hwnd,0)
        return True
    u.EnumWindows(visit,None)
    k.FreeConsole()
    if k.AttachConsole(pid):
        hwnd=k.GetConsoleWindow()
        if hwnd:u.ShowWindow(hwnd,0)
        k.FreeConsole()
deadline=time.monotonic()+180
while time.monotonic()<deadline:
    try:
        for record in records():hide(record)
    except (OSError,ValueError,KeyError):pass
    time.sleep(0.8)
