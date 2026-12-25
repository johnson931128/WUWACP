從一台電腦看懂 Machine
當你按下 Enter，哪段程式在等資料？從模擬器的邊界、物件生命週期與執行預算，建立全書共用的模型。
src/machine.cpp include/wuwacp/machine.hpp src/main.cpp tests/machine.cpp
## 先分清兩台電腦

你在 Windows 執行 `wuwacp.exe`。Windows 與真正執行 C++ 的處理器合稱 **Host（主機）**。這個行程在自己的記憶體裡維護另一台電腦的狀態。它有 RISC-V 的程式計數器、暫存器、RAM 和裝置。執行在裡面的程式，例如 WUWAOS，稱為 **Guest（客體）**。

假設 Guest 執行 `sb t1, 0(t0)`，而 t0 存著 `0x10000000`。這個地址只在 Guest 實體位址圖中有意義。C++ 不會把它轉成 Windows 指標。它將位址、值與寬度交給記憶體介面，逐層抵達 UART，最後由 Host 提供的輸出函式顯示一個字元。

@map

圖中的實線表示要求的去向。反向通知另走中斷路徑。磁碟可透過 DMA 直接存取 Guest RAM。這兩條路都不需要 Guest 重新執行一條資料搬運指令。

## 誰保存哪些狀態

|物件|輸入|擁有或更新的狀態|
|---|---|---|
|Machine|映像、模式、輸出函式、磁碟路徑|Hart、平台實例、最後一次 step 結果|
|Hart|一個 MemoryInterface|PC、32 個整數暫存器、CSR、原子保留、等待狀態|
|Platform|配置與裝置映像|RAM、ROM、Bus、UART、Timer、CLINT、PLIC、選用的 Block|
|Mmu|Bus 與 CSR 的參照|依當下控制位重新走訪頁表，不保留翻譯快取|
|前端|Host 鍵盤、檔案與選項|終端輸出、執行預算或 Workbench 顯示紀錄|

`Platform` 是 Machine 的私有結構。Bus 保存端點參照，沒有接管裝置所有權。物件配置後，裝置地址必須有效直到 Bus 不再使用。這也解釋了為什麼 Machine 禁止複製，重置時清理原物件而不隨意搬移它們。

## 從建立到第一次取指

1. 前端先解析輸入。裸機和 Direct 讀 ELF，Firmware 讀原始韌體與 Flash。
2. 平台建立裝置並登記實體位址區間。配置錯誤在第一條指令之前回報。
3. `reset()` 還原 RAM 映像、清除 UART 接收狀態與 CPU 狀態。系統模式另初始化中斷控制器、磁碟傳輸狀態及裝置樹。
4. `run(budget)` 開始逐次推進。回傳值是成功完成的指令數。

@src src/machine.cpp|unsigned Machine::run|14

**執行槽位**是這個迴圈的一次嘗試。每個槽位先推進時間。若 CPU 正在等中斷，可能只更新時鐘。若已有可接收的中斷，CPU 會改變控制流。只有真的進入 `Hart::step` 且成功才增加 retired。retired 也叫「退休指令數」，表示效果已完成的指令數。

## 三種啟動契約

|模式|初始狀態|誰處理例外|適用場景|
|---|---|---|---|
|Bare|1 MiB，M，預設 RAM 起點或 ELF entry|遇 Trap 停下供觀察|組語、裸機 ELF|
|Direct|128 MiB，S，核心 ELF entry|Guest Trap，S 態 ECALL 由最小 SBI 接手|核心開發|
|Firmware|128 MiB，M，PC = 0x1000|Guest Trap，OpenSBI 也在 Guest 執行|完整磁碟開機|

在 Bare 模式，執行 `ebreak` 後再次 Run 仍停在原處。系統模式則可前往處理常式。磁碟重置只清除傳輸狀態，已寫入的檔案內容保留。

## 自我檢查

如果 `run(100)` 回傳 63，是否代表模擬器漏掉 37 條指令？

@answer 不一定。先看模式。Bare 可能提前遇到 Trap。系統模式可能經歷中斷進入、同步例外或 WFI 等待。沒有每個槽位的事件紀錄，單憑差額不能反推出唯一原因。
