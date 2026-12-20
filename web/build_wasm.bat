@echo off
rem Configure and build the WebAssembly target with the portable toolchain.
setlocal

set "ROOT=%~dp0.."
set "TOOLCHAIN=C:\Users\Public\poolup-toolchain"

set "EMSDK=%TOOLCHAIN%\emsdk"
set "EMSDK_NODE=%TOOLCHAIN%\emsdk\node\24.19.0_64bit\node.exe"
set "EMSDK_PYTHON=%TOOLCHAIN%\emsdk\python\3.13.3_64bit\python.exe"
set "PATH=%TOOLCHAIN%\emsdk;%TOOLCHAIN%\emsdk\upstream\emscripten;%TOOLCHAIN%\ninja;%TOOLCHAIN%\cmake\bin;%PATH%"

cmake -S "%ROOT%" -B "%ROOT%\build-wasm" -G Ninja -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_TOOLCHAIN_FILE="%TOOLCHAIN%\emsdk\upstream\emscripten\cmake\Modules\Platform\Emscripten.cmake" ^
  -DCMAKE_MAKE_PROGRAM="%TOOLCHAIN%\ninja\ninja.exe"
if errorlevel 1 exit /b 1

ninja -C "%ROOT%\build-wasm"
if errorlevel 1 exit /b 1

echo.
echo Output: %ROOT%\web\poolup.js and %ROOT%\web\poolup.wasm
endlocal
