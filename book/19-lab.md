實驗室︱驗證磁碟開機
想親眼看到 WUWAOS 開機，怎樣才知道自己做到哪一步？先認得畫面，再做一次成功和一次刻意失敗的實驗。
tests/firmware.py tests/timeslice.py tests/fixtures/timeslice.S tests/runner.cpp tests/CMakeLists.txt tests/README.md docs/FIRMWARE.md
## 第一次操作，先選一條路

- **電腦上已經有這個專案和開機檔案**，先做下面的檔案檢查。四列都顯示 True，就能用副本嘗試開機。只使用你信任的檔案。
- **從 GitHub 剛下載原始碼**，通常還沒有編譯好的程式和映像。請先照[第 15 章](15-elf.html)建置，再看本章「準備相同條件」。網站本身只能閱讀和操作算例，真正的電腦模擬器在你的主機執行。
- **只想先讀懂畫面**，直接看下方的開機紀錄，不需要安裝任何東西。

在 Windows 的 WUWACP 專案資料夾開啟 PowerShell。以下用本書實驗時的 `build/p7` 路徑，若使用「準備相同條件」一節另做的磁碟，請改成 `build/book-lab`。`../WUWAOS` 指上一層資料夾裡另一個名叫 WUWAOS 的專案。

```powershell
Test-Path ./build/release/wuwacp.exe
Test-Path ./build/p7/fw.bin
Test-Path ../WUWAOS/build/boot-flash.img
Test-Path ./build/p7/boot.img
```

True 代表這個位置有東西，還不能保證內容正確。四項依序是模擬器、韌體、開機載入程式和磁碟。先關閉正在使用這份磁碟的模擬器。以下命令會為這一次操作建立獨立副本，並顯示它的位置。

```powershell
$disk = "build/p7/session-$([guid]::NewGuid()).img"
Copy-Item build/p7/boot.img $disk -ErrorAction Stop
Write-Output $disk
./build/release/wuwacp.exe --firmware --console build/p7/fw.bin --flash ../WUWAOS/build/boot-flash.img --disk $disk
```

`--firmware` 選擇從韌體開機。`--console` 讓你能在終端機打字。`--flash` 後面是開機載入程式所在的映像，`--disk` 後面是這次實際使用的磁碟副本。每次重新執行整段都會建立新副本。要沿用這次的資料，請記下輸出的檔名，下次把最後一行的 `$disk` 換成那個檔名。

## 怎麼判斷真的開好了？

以下只摘出幾行容易辨認的文字，中間還會有其他訊息。

```text
OpenSBI v1.3
WUWAOS firmware loader
boot: entering kernel
WUWAOS booting...
[fs] Mounted existing WUFS volume
wuwaos/>
```

前三行說明早期程式已經運作，準備交給核心。第四行是核心自己傳來的消息。第五行說核心找到磁碟上原有的檔案系統。等到最後一行再打 `echo hello` 並按 Enter，看到 `hello` 和新的提示符，就確認輸入與輸出來回都通了。

可以再試 `ls` 看有哪些檔案，或輸入 `ps` 查看正在運作的程式。要離開互動模式，按住 Ctrl 再按右方括號鍵 `]`。這會結束模擬器，請先等寫入工作完成。

第一次看到一大串英文，不必每行都懂。下面是本書驗證時，使用磁碟副本依序執行這三個指令的部分輸出。每次分到的編號和計數可能不同。

|畫面出現的文字|它在說什麼|
|---|---|
|`[thread] PID=2 TID=2 Ready -> Running`|核心把一個工作從「準備好了」改為「正在執行」。PID 是程式這次執行的編號，TID 是其中一條執行緒的編號。|
|`hello`|這才是 `echo hello` 要印給你的文字。|
|`[exit] PID=2 status=0`|剛才的程式已經結束，回報成功。中間即使看到 Zombie，也只表示工作已結束、還在等上層收取結果。|
|`bin/`、`boot/`、`dev/`、`home/`|這是 `ls` 列出的四個目錄。第 17 章提過的核心檔案就在 `boot/` 裡。|
|`1 0 shell Running`|`ps` 顯示負責接收命令的 Shell 還在運作。|
|`submitted=43 completed=43`|這次觀察時已送出 43 筆磁碟要求，也完成 43 筆。接著還要看 `io_errors=0` 和 `protocol_errors=0`，確認沒有記錄讀寫或通訊格式錯誤。|

接下來的兩組實驗把人眼觀察改成由程式逐條檢查。第二組故意讓核心消失，藉此確認剛才成功開機時，載入程式真的有去磁碟找它。

@deeper

## 準備相同條件

建置是把程式原始碼轉換成可以執行的檔案。Release 是為一般使用而開啟最佳化的版本。先完成[第 15 章的建置步驟](15-elf.html#s1)。以下以 Windows PowerShell 配合 Ubuntu WSL 為例。WSL 讓 Windows 可以執行 Linux 工具。`wsl -d Ubuntu` 表示請指定的 Ubuntu 環境執行後面的命令。相鄰目錄 `../WUWAOS` 使用版本 `64b6640` 和該專案的工具鏈，在該目錄執行 `make build/boot-flash.img build/kernel-disk.elf`。回到 WUWACP，確認 Ubuntu 已安裝含 generic FW_DYNAMIC 的 QEMU。需要自己的韌體與磁碟，本站不提供這些二進位檔。

```powershell
New-Item -ItemType Directory -Path build/book-lab -ErrorAction Stop
wsl -d Ubuntu -- cp /usr/share/qemu/opensbi-riscv64-generic-fw_dynamic.bin build/book-lab/fw.bin
python ../WUWAOS/tools/make_disk.py --image build/book-lab/boot.img --kernel ../WUWAOS/build/kernel-disk.elf
```

使用全新的目錄。若目錄已存在，請換名並同步調整以下路徑。SHA-256 是依照檔案內容算出的一串比對值。PowerShell 的 `Get-FileHash build/book-lab/fw.bin` 可以算出韌體的比對值。記下各映像 SHA-256，與章末 FIRMWARE.md 的版本紀錄比對。檔案系統寫入後，映像雜湊可能改變。

## 正向實驗與反向對照

```powershell
python tests/firmware.py build/release/wuwacp.exe build/book-lab/fw.bin ../WUWAOS/build/boot-flash.img build/book-lab/boot.img
python tests/firmware.py build/release/wuwacp.exe build/book-lab/fw.bin ../WUWAOS/build/boot-flash.img build/book-lab/boot.img --missing-kernel
```

測試程式各建立一份暫存磁碟。第一組依序找 OpenSBI、Flash Loader、核心、WUFS 掛載、echo、ls、ps 和最後的提示符，並要求磁碟診斷沒有 I/O 和協定錯誤。第二組更動副本的目錄項，要求缺檔訊息出現，而且不可進入核心。兩組使用有限預算，模擬器退出碼應為 3，Python 完成判定後才回傳測試結果。

|版本 57f5cf6、Windows、OpenSBI v1.3|執行槽上限|實測退休指令|結果|
|---|---:|---:|---|
|完整磁碟|150000000|123782233|PASS|
|缺少核心|10000000|4136512|PASS|

這些數字只描述此版本和輸入。退休指令數表示工作量，elapsed_ns 包含 Host 執行成本。不要用一次測得的牆鐘時間推算 Guest 時脈。

## 互動觀察與定位

```powershell
Copy-Item build/book-lab/boot.img build/book-lab/session.img
./build/release/wuwacp.exe --firmware --console build/book-lab/fw.bin --flash ../WUWAOS/build/boot-flash.img --disk build/book-lab/session.img
```

等待每次提示符後再依序輸入 `echo phase7`、`ls`、`ps`，最後按 Ctrl+]。若想排除早期開機因素，可另備一份磁碟，用 `./build/release/wuwacp.exe --direct --console ../WUWAOS/build/kernel.elf --disk build/book-lab/direct.img`。Direct 需要額外建置該 ELF。兩條路徑的中斷與計時環境也有差異。

|最後可見的現象|下一筆觀察|相關章|
|---|---|---|
|CLI 立即離開，碼 2|檔案形式、Flash 大小與參數順序|15、18|
|完全沒有字元，預算耗盡|PC 是否走出 Reset ROM，a1、a2 的值與 UART 地址|10、16、17|
|OpenSBI 已辨認下一站|S-mode 取 Flash 的 PMP 權限與 Trap 值|06、09|
|Loader 找不到磁碟|掃描的 DeviceID、協商狀態與 QueueReady|13|
|磁碟無進展|avail 與 used 差、status、IRQ ACK、PLIC complete|12、14|
|進入核心後停止|satp 切換、首個取指映射與 stval|06、08|
|能輸入卻無法切換工作|mtimecmp、MTIP、STIP、SIE 與排程輸出|05、11|

## 單獨量測一種硬體

```sh
cmake --build build/release --target bench_mmu
./build/release/tests/bench_mmu 10
```

將 mmu 替換為 cpu、csr、privilege、ram、bus、uart、timer、plic、block、machine、pmp、clint 或 rom 可選跑其他項目。數字指定重複次數。看 PASS / FAIL，再看 runs、elapsed_ns 和 guest_retired。純裝置測試可能沒有執行 Guest 指令。各工具獨立執行，平常建置不會自動跑整套測試。

## 如何讀 QEMU 比對

本版紀錄中的 QEMU 8.2.2 也到達 shell，下一站與 DTB 地址一致。但 QEMU 使用 PLIC context 1、95 個來源，本機為 context 0、31 個來源，回報的特權版本亦有差異。比對時應先對齊硬體描述，再比較同一事件的架構結果。完整 ISA 差分、其他韌體版本與 Flash 寫入驗證列為 NOT_RUN。Flash 寫入本身不在目前模型內。

## 自我檢查

正向測試的 UART 已出現一次提示符，為何腳本仍可能報 FAIL？

@answer 腳本還檢查命令回顯、輸出順序、磁碟錯誤、末尾提示符與非零退休數等條件。找第一個 Missing stage，對照實際 UART 尾端，才能區分介面變動與硬體失敗。
