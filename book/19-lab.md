實驗室︱驗證磁碟開機
建立可丟棄的測試磁碟，設計正反兩組實驗。用最後一個可觀察的事件，縮小下一步要檢查的範圍。
tests/firmware.py tests/timeslice.py tests/fixtures/timeslice.S tests/runner.cpp tests/CMakeLists.txt tests/README.md docs/FIRMWARE.md
## 準備相同條件

先完成第 15 章的 Release 建置。以下以 Windows PowerShell 配合 Ubuntu WSL 為例。相鄰目錄 `../WUWAOS` 使用版本 `64b6640` 和該專案的工具鏈，在該目錄執行 `make build/boot-flash.img build/kernel-disk.elf`。回到 WUWACP，確認 Ubuntu 已安裝含 generic FW_DYNAMIC 的 QEMU。需要自己的韌體與磁碟，本站不提供這些二進位檔。

```powershell
New-Item -ItemType Directory -Path build/book-lab -ErrorAction Stop
wsl -d Ubuntu -- cp /usr/share/qemu/opensbi-riscv64-generic-fw_dynamic.bin build/book-lab/fw.bin
python ../WUWAOS/tools/make_disk.py --image build/book-lab/boot.img --kernel ../WUWAOS/build/kernel-disk.elf
```

使用全新的目錄。若目錄已存在，請換名並同步調整以下路徑。記下各映像 SHA-256，與章末 FIRMWARE.md 的版本紀錄比對。檔案系統寫入後，映像雜湊可能改變。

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
