# Electron System Monitor 0.1.0

<img width="834" height="811" alt="image" src="https://github.com/user-attachments/assets/ab9f7190-8719-4769-9307-28ca3c068fe8" />

現有 LVGL System Monitor 的獨立桌面版本。Electron + Vue 3／TypeScript 重做視窗，沿用 LVGL 1.8.1 的平台取樣 C 原始碼；不需要安裝 LVGL、SDL2 或 FreeRTOS。原 LVGL repo 未修改。

## 功能

- 預設內容尺寸 820 × 760 px。820 px 起為雙欄，低於 820 px 為單欄；DIMM 無論寬窄都是一個插槽一列。
- Dashboard 的 System Usage 顯示 CPU、各 GPU、記憶體、系統磁碟，約每秒更新。GPU 百分比是忙碌程度，不是 VRAM。CPU 第一筆取樣前、驅動不支援或無權限時，顯示 Unavailable，不充作 0%。
- Device Info 依序是 Board、OS、CPU、GPU、DRAM；主機板顯示廠牌、型號、BIOS/UEFI 版本與 Build Date（沿用韌體發行日）。DIMM 欄是模組廠牌，不是顆粒廠牌；只有韌體確認未裝才顯示 Empty。
- 保留個別頁的捲動位置。頁籤可用方向鍵或 Home／End 操作。右上角為本機日期與時間。
- About 顯示程式與 Electron／Chromium／Node.js 版本及建置生成的 SPDX 2.3 清單。範圍是直接 runtime 與打包進前端的套件，不是逐一列舉 Chromium 內部元件，也不是 CVE 掃描。這版沒有 CVE 按鈕。

## Ubuntu／Linux x64：從原始碼啟動

使用 Node.js 22.12+（本次 Node 24）、npm、CMake 3.22+、C 編譯器，以及可用的桌面工作階段。以下使用 Ninja；若電腦不是這個配置，可用預設 CMake 產生器。建置時需下載 npm 套件和固定版本的 Electron。監控執行不需要上網。

```bash
sudo apt install build-essential cmake ninja-build
export CMAKE_GENERATOR=Ninja
npm ci
npm run build
npm start
```

若缺少桌面函式庫，先用 `ldd node_modules/electron/dist/electron` 確認缺少哪個套件。不要將停用 Chromium 沙箱當作一般安裝步驟。

## Windows 10／11 x64：從原始碼啟動

安裝 Node.js 22.12+、CMake 3.22+ 與 C 工具鏈。若沿用 MSYS2 UCRT64，在 UCRT64 終端安裝 `mingw-w64-ucrt-x86_64-gcc` 和 `mingw-w64-ucrt-x86_64-ninja`，再用 PowerShell：

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
$env:CMAKE_GENERATOR = "Ninja"
$env:CC = "gcc"
npm.cmd ci
npm.cmd run build
npm.cmd start
```

若改用 Visual Studio C 編譯器，請在對應的 Developer PowerShell 內使用 CMake 預設產生器。切換編譯器時要用乾淨的建置目錄，不要混用舊 CMake cache。

## 產生免安裝的應用程式資料夾

完成上述建置後，在各目標平台執行 `npm run package`；輸出會顯示在 `artifacts/`。Windows 開啟 `SystemMonitor.exe`，Linux 開啟 `system-monitor`。保留整個輸出資料夾，不要只移動執行檔。這不是簽章安裝包，也不自動更新。Windows 原生執行仍須實測。

## 在 Linux x64 一次打包兩平台

保留原來的單平台 `npm run package`。如果要從 Linux／Ubuntu x64 一次產生 Linux 與 Windows x64 的免安裝包，額外需要 `curl`、`zip`、`unzip`，以及可執行的 x86_64 MinGW 交叉編譯器。建議 LLVM MinGW UCRT；若不在 PATH，請用 `MINGW_CC` 指定。

```bash
sudo apt install curl zip unzip
npm ci
MINGW_CC=/你的/llvm-mingw/bin/x86_64-w64-mingw32-clang npm run package:all
# 若 x86_64-w64-mingw32-clang 已在 PATH，直接執行 npm run package:all
```

指令會建置 Linux 版與 Windows 取樣程式，並依鎖定的 Electron 版本下載 Windows runtime；校驗 SHA-256 後才解壓。若已下載相同版本的官方 ZIP，可設 `ELECTRON_WINDOWS_ZIP=/path/to/electron-v<version>-win32-x64.zip` 省去重新下載，仍會驗證校驗碼。首次安裝 npm 相依以及 Linux 的 Electron runtime 仍需網路或本機快取。

成功後在 `artifacts/electron-system-monitor-<version>-release-*/` 產出兩個 ZIP 與 `SHA256SUMS`，可在該目錄執行 `sha256sum -c SHA256SUMS`。每次使用新目錄，不覆蓋上一份發行包；對應的 `artifacts/.package-all-work-*/` 保留中間產物，可擇時自行清理。需要為兩個 runtime 預留數 GB 磁碟空間。

打包只核對 Windows 執行檔的架構與 ZIP 完整性，不等於在原生 Windows 跑過。此指令不提交或上傳 GitHub，也不做簽章或製作安裝程式。

## 驗證

```bash
npm run typecheck
npm test
npm run test:gui
# Linux：沒有實體桌面時可用 Xvfb 執行同一套視窗驗證
xvfb-run -a -s "-screen 0 1280x900x24" npm run test:gui
```

GUI 測試會開可見視窗並改變其寬度，檢查真實取樣、時鐘、820／819 px 切換、分頁捲動、介面隔離和 SPDX 清單。要留畫面，可先設定 `MONITOR_TEST_SCREENSHOT_DIR`。Windows 也可從 PowerShell 執行 `npm.cmd test` 和 `npm.cmd run test:gui`，再對照工作管理員；合成或交叉編譯測試不能替代實機讀值。

## 遷移界線

- `ui/` 是新的前端，`desktop/` 是 Electron 主程序及 preload，`native/collector.c` 是逐行 JSON 的唯讀介面。
- `native/legacy/` 沿用 [LVGL 1.8.1 公開來源](https://github.com/marktsai0316/lvgl-system-monitor/tree/89cef292491942725bcd748936c97455d4064f99/src)中的硬體取樣，不調用原 UI。Linux 由 /proc、/sys、DMI 和選用的 NVML 取得資訊；Windows 由 Windows API、SMBIOS、DXGI、PDH 取得。既有平台限制仍然存在。
- 介面不能執行任意指令；Electron 主程序只啟動固定的本機取樣程式，不經 shell，僅把經驗證的快照傳給介面。沒有遠端內容、遙測或序號欄位。
- `dist-ui/system-monitor.spdx.json` 隨建置生成，也會進入應用程式資料夾。Electron runtime 授權資訊以發行檔附帶的 notices 為準。本專案未自行替上游原始碼加上新授權。
- `changes.diff` 是相對空專案的 Git patch，可用 `git apply --check` 驗證；不是套用在既有 LVGL repo 上的改動。
