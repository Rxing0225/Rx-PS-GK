param([string]$baseline,[string]$candidate,[string]$fixture,[string]$working)
$ErrorActionPreference='Stop'
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public class EditorCheck {
 public delegate bool Callback(IntPtr hwnd, IntPtr data);
 [DllImport("user32.dll")] static extern bool EnumThreadWindows(uint id, Callback cb, IntPtr arg);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder name, int n);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder text, int n);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
 [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr SendMessage(IntPtr h,uint m, IntPtr w,string l);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr h,IntPtr c,string name,string title);
 [DllImport("user32.dll")] static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h,out Rect z);
 [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
 [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
 [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
 [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleBitmap(IntPtr dc,int w,int h);
 [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc,IntPtr b);
 [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
 [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr b);

 struct Rect { public int x,y,w,h; }
 [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr ctx);

 public static string Trial(IntPtr h) {
    SetThreadDpiAwarenessContext((IntPtr)(-4));
    Rect rect; GetClientRect(h,out rect);
    double dpi=GetDpiForWindow(h)/96.0;
    IntPtr display=GetDC(h), dc=CreateCompatibleDC(display), bitmap=CreateCompatibleBitmap(display,rect.w,rect.h);
    IntPtr previous=SelectObject(dc,bitmap);
    try {
        Action paint=()=>SendMessage(h,0x318,dc,(IntPtr)4);
        Action<int> key=(k)=>SendMessage(h,0x100,(IntPtr)k,IntPtr.Zero);
        paint();
        int at=(int)((rect.w/dpi<1050?456:505)*dpi)+((int)(26*dpi)<<16);
        SendMessage(h,0x201,(IntPtr)1,(IntPtr)at);
        SendMessage(h,0x202,IntPtr.Zero,(IntPtr)at);
        System.Threading.Thread.Sleep(180);
        IntPtr edit=FindWindowEx(h,IntPtr.Zero,"EDIT",null);
        if(edit==IntPtr.Zero)throw new Exception("Search edit missing");
        SendMessage(edit,0x000C,IntPtr.Zero,"逆光");
        var timer=System.Diagnostics.Stopwatch.StartNew();
        key(13);paint();
        double first=timer.Elapsed.TotalMilliseconds;
        if(FindWindowEx(h,IntPtr.Zero,"EDIT",null)!=IntPtr.Zero)throw new Exception("Search did not close");
        key(40);paint();
        double second=timer.Elapsed.TotalMilliseconds-first;
        System.Threading.Thread.Sleep(5500);
        paint();
        key(27);paint();
        SendMessage(h,0x201,(IntPtr)1,(IntPtr)at);
        SendMessage(h,0x202,IntPtr.Zero,(IntPtr)at);
        if(FindWindowEx(h,IntPtr.Zero,"EDIT",null)==IntPtr.Zero)throw new Exception("Search did not reopen");
        key(27);
        return string.Format("{0}x{1} to_first_dispatch_ms={2:0.00} next_dispatch_ms={3:0.00}",rect.w,rect.h,first,second);
    } finally {
        SelectObject(dc,previous);DeleteObject(bitmap);DeleteDC(dc);ReleaseDC(h,display);
    }
 }
 public static IntPtr Find(uint thread) {
    IntPtr found = IntPtr.Zero;
    EnumThreadWindows(thread, delegate(IntPtr h, IntPtr p) {
        var name = new StringBuilder(100);
        GetClassName(h,name,100);
        if(name.ToString()=="OfflineImageWindow")found=h;
        return true;
    },IntPtr.Zero);
    return found;
 }
}
'@
$profileRoot=(New-Item -ItemType Directory -Path (Join-Path $working ([guid]::NewGuid().ToString('N')))).FullName
'Hidden window. Search 逆光, Enter + WM_PRINTCLIENT, Down + WM_PRINTCLIENT. First response includes coarse preview where available. No pixel readback or final-frame timings.'
foreach($exe in @($baseline,$candidate)) {
    $p=Start-Process -FilePath $exe -ArgumentList ('"'+$fixture+'"') -WindowStyle Hidden -WorkingDirectory $working -Environment @{LOCALAPPDATA=$profileRoot} -PassThru
    $found=[IntPtr]::Zero
    try {
        for ($i=0;$i -lt 150 -and !$p.HasExited;$i++) {
            Start-Sleep -Milliseconds 100
            $p.Refresh()
            foreach ($t in $p.Threads) {
                $found=[EditorCheck]::Find($t.Id)
                if ($found -ne [IntPtr]::Zero){break}
            }
            if ($found -ne [IntPtr]::Zero){break}
        }
        if (!$found){throw 'No window'}
        Start-Sleep -Milliseconds 1200
        $data=[EditorCheck]::Trial($found)
        Write-Output "$((Get-Item -LiteralPath $exe).VersionInfo.FileVersion) $data"

        [void][EditorCheck]::PostMessage($found,0x10,[IntPtr]::Zero,[IntPtr]::Zero)
        if (!$p.WaitForExit(15000) -or $p.ExitCode){throw 'Exit failure'}
    } finally {
        if (!$p.HasExited){Stop-Process -Id $p.Id}
    }
}
'Search and return from preview PASS'
