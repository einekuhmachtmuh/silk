# Filament Native (C / Direct3D 11.1)

Native Windows C11 of
https://play.liyue.io/filament/ 
(i.e. silk.html)
目標是Directx Feature Level 11_1(以Intel HD graphic 4400做開發)

## 建置
請下載 MSYS2，並開啟 UCRT64 終端機後執行以下安裝指令:

    pacman -S --needed mingw-w64-ucrt-x86_64-toolchain git

如果不想自己選GCC套件可以直接

    pacman -S mingw-w64-ucrt-x86_64-gcc git

GCC安裝完成後就可以clone本branch

    git clone -b native-d3d11-stable-0.0 https://github.com/einekuhmachtmuh/silk/ [你想clone的目標路徑]

然後切到你clone的地方

    cd [你clone的目標路徑]

然後用scripts資料夾下的build.sh自動編譯即可，如果只要主程式不要除錯請執行:

    ./scripts/build.sh release

要效能測量或除錯把release改成debug。然後以下列方式執行

    [silk_native.exe的路徑] >> [你想放debug log的檔案路徑] 2>&1

clean則是會直接清空dist跟build兩個編譯結果所在的資料夾。
編譯好的主程式會放在dist資料夾下: (目的檔則在build下)

    dist/
      silk_native.exe
      shader/

編譯過程中會自動編譯渲染器，如果要重新編譯渲染器可以執行build下的shader_test.exe。
編譯過程中會自動檢查dll依賴路徑(理論上不需要Msys2就可以直接執行)，不放心的話可以再執行

    objdump -p dist/silk_native.exe | grep "DLL Name"

## 操作

- 左鍵拉絲襪裙子，或是旋轉視角。 
- 右鍵平行或上下移動視角。
- 滑鼠滾輪拉遠拉近
- Esc會直接結束程式
