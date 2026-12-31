@echo off
rem Builds setup.exe with the C# compiler that comes with Windows; build.py adds the mod behind it.
cd /d "%~dp0"
set N=C:\Windows\Microsoft.NET\Framework64\v4.0.30319
"%N%\csc.exe" /nologo /target:winexe /platform:x64 /optimize+ /out:setup.exe /win32manifest:app.manifest /win32icon:icon.ico /resource:window.xaml,window.xaml /lib:"%N%\WPF" /r:PresentationFramework.dll /r:PresentationCore.dll /r:WindowsBase.dll /r:System.Xaml.dll /r:System.IO.Compression.dll /r:System.Web.Extensions.dll setup.cs || exit /b 1
echo Built setup.exe
