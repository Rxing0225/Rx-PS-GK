@echo off
cd /d "%~dp0"
call env.cmd
set "CMAKE=%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "PATH=%CMAKE%\CMake\bin;%CMAKE%\Ninja;%PATH%"
cmake -S zlib-1.3.2 -B z -G Ninja -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_EXE_LINKER_FLAGS=/MANIFEST:NO -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DZLIB_BUILD_EXAMPLES=OFF -DZLIB_BUILD_TESTING=OFF -DCMAKE_POLICY_DEFAULT_CMP0091=NEW
if errorlevel 1 exit /b 1
cmake --build z --target zlibstatic --parallel 4
if errorlevel 1 exit /b 1
copy /Y z\zconf.h zlib-1.3.2\zconf.h
for %%f in (z\*.lib) do set "ZLIB=%CD%\%%f"
cmake -S tiff-4.7.1 -B t -DCMAKE_POLICY_DEFAULT_CMP0091=NEW "-DCMAKE_C_FLAGS_RELEASE=/MT /O2 /Ob2 /DNDEBUG" -G Ninja -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_EXE_LINKER_FLAGS=/MANIFEST:NO -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DBUILD_SHARED_LIBS=OFF -Dtiff-tools=OFF -Dtiff-tests=OFF -Dtiff-docs=OFF -Dtiff-contrib=OFF -Dcxx=OFF -Djpeg=OFF -Dwebp=OFF -Djbig=OFF -Dzstd=OFF -Dlerc=OFF -Dlzma=OFF -Dlibdeflate=OFF -Dzlib=ON "-DZLIB_INCLUDE_DIR=%CD%\zlib-1.3.2" "-DZLIB_LIBRARY=%ZLIB%"
if errorlevel 1 exit /b 1
cmake --build t --target tiff --parallel 4
exit /b %errorlevel%
