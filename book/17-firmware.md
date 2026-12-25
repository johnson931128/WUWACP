從 Reset ROM 到 WUWAOS
沿著 PC 的四次交接，追蹤 OpenSBI、唯讀 Flash 和磁碟之間的關係，找出誰真正讀取了核心。
src/memory/rom.cpp include/wuwacp/memory/rom.hpp src/machine.cpp tests/rom.cpp tests/firmware.py docs/FIRMWARE.md
## 開機前，哪些資料已在 RAM？

Host 準備不超過 2 MiB 的非空原始 FW_DYNAMIC、剛好 32 MiB 的唯讀 Flash 映像，以及可寫的磁碟後端。Machine 把韌體放在 RAM 底部，建立 DTB，映射 ROM、Flash、CLINT、PLIC、UART 和 VirtIO。此時 PC 還在 `0x1000`，核心 ELF 留在檔案系統中。

@flow 0x1000 Reset ROM|0x80000000 OpenSBI|0x20000000 Flash Loader|VirtIO 讀 WUFS|0x80200000 核心

## 六條指令的工作

@src src/memory/rom.cpp|Rom Rom::reset_rom|25

ROM 前 24 bytes 由六條 32 位指令構成。以 PC 為基準找出資料區，讀 mhartid 到 a0、DTB 地址到 a1，令 a2 指向 `0x1028`。從 `0x1018` 取出韌體入口後跳轉。位置 `0x1020` 存放的是 DTB 的地址，樹本身仍在 RAM 頂端附近。

依照 [OpenSBI v1.3 的 fw_dynamic_info](https://github.com/riscv-software-src/opensbi/blob/v1.3/include/sbi/fw_dynamic.h)，本機器使用六個 RV64 欄位，每欄 8 bytes。

|ROM 地址|值|語義|
|---|---|---|
|0x1028|0x4942534f|格式識別，低位元組起為 OSBI|
|0x1030|2|資料版本|
|0x1038|0x20000000|下一段程式的入口|
|0x1040|1|下一段以 S-mode 執行|
|0x1048|0|選項|
|0x1050|0|開機 Hart|

## M-mode 建立下層執行環境

OpenSBI 是在 Hart 上逐條執行的 Guest 程式。它解析 DTB、探測 CSR、設定 PMP 和中斷委派，然後轉交 S-mode。若只看到 OpenSBI 的早期輸出，先查它辨認的記憶體、下一站地址與模式。錯誤的 PMP 邊界可能直到 S-mode 第一次取 Flash 指令時才顯現。

系統執行期間 OpenSBI 仍可收到 M-mode Trap。例如核心設定計時器的 ECALL 進入韌體，韌體操作 CLINT，再把到期事件傳往 S-mode。第 16 章的 direct_sbi 僅用於 Direct 模式。

## Flash 如何找到檔案

[WUWAOS Bootloader 的交接程式](https://github.com/johnson931128/WUWAOS/blob/64b6640/bootloader/boot.c#L354-L424) 在 Flash 中執行。它辨認 VirtIO 裝置、協商佇列、發送區塊讀取，再依 WUFS 目錄找到 `/boot/kernel.elf`。VirtIO 只看得到磁區、長度和實體緩衝區，檔名的意義完全在 Guest 端。

接著由 Guest 解析 ELF、把可載入段放入 RAM、準備核心入口並交接。核心會自行初始化頁表、驅動與檔案系統。看到 `boot: entering kernel` 只證明 Loader 已準備跳轉。還要看到核心的 Sv39 訊息、掛載結果與 `wuwaos/>`，才能確認後面的環節。

## 自我檢查

保留相同韌體與 Flash，只在磁碟副本移除核心檔名。預期最後能到哪一步？

@answer OpenSBI 和 Flash 程式仍能執行。Loader 讀得到檔案系統，卻找不到 /boot/kernel.elf，應報 missing 並停在交接前。第 19 章提供可重現的對照實驗。
