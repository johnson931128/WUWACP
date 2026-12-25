例外、中斷與返回
從一次 U-mode ECALL 走到 SRET，再比較計時器的向量入口。學會讀取原因碼，找出誰該調整返回 PC。
src/cpu/trap.cpp include/wuwacp/cpu/exception.hpp src/cpu/hart.cpp src/machine.cpp tests/privilege.cpp
## 兩條路匯入相同入口

同步例外是目前指令造成的事件，例如非法編碼。非同步中斷由裝置或軟體設為待處理，Machine 在下一次取指前評估。以 64 位 cause 表示時，bit 63 是中斷標誌，剩下的位元表示事件編號。同步的 5 是讀取存取錯誤，中斷的 5 是監督者計時器，不能只印低位。

@flow 判斷事件|委派至 M 或 S|儲存 EPC、cause、tval|更新狀態並跳到向量|軟體處理後 xRET

## 選擇目標與入口

M 執行中發生的事件不往下委派。其餘同步事件查 medeleg，非同步查 mideleg。中斷還要先滿足 `mip & mie`。目標高於當前權限時可進入；目標與當前相同需對應的 xIE；目標低於當前則等待。本版從 MEI、MSI、MTI、SEI、SSI、STI 依序挑第一個合格者。

`x` 在 xepc、xstatus 等名稱代表所選權限。xTVEC 低兩位為模式，其餘為 BASE。Direct 向量一律進 BASE。Vectored 模式只對中斷使用 `BASE + 4 × code`，同步例外仍進 BASE。這裡的 Direct 是向量模式，與 CLI 的 Direct Boot 獨立。

@src src/cpu/trap.cpp|void Hart::enter_trap|21

## 手算 U → S → U

假設目前為 U，PC=0x400124，medeleg 已授權 bit 8，stvec=0x80201001，SIE 先前為 1。

|時刻|狀態變化|原因|
|---|---|---|
|執行 ECALL|sepc=0x400124，scause=8，stval=0|U 的環境呼叫是同步事件|
|入口|SPP=0，SPIE=1，SIE=0，PC=0x80201000|保存前一身分與開關，進 S|
|核心完成服務|Guest 將 sepc 改為 0x400128|ECALL 長 4 bytes，軟體選擇略過|
|SRET|PC=0x400128，身分 U，SIE=1，SPIE=1，SPP=0|恢復先前狀態|

如果是計時器中斷 5，向量入口會是 `0x80201014`。若是缺頁，修補頁表後一般保留 sepc，讓原指令重試。盲目對任何例外都加 4，會漏掉尚未完成的操作，也會破壞壓縮指令的邊界。

MRET 使用 MPP、MPIE 與 mepc，只有 M 可執行。SRET 在 U 非法，S 中還受 TSR 限制。返回到低於 M 的身分時清 MPRV。這裡的返回只處理架構控制狀態，Guest 仍要恢復通用暫存器。

## 原因碼速查

以下是中斷旗標為 1 時的編號，按本版仲裁順序排列。編號也對應 mip 與 mie 的位元位置。仲裁器認得一個編號，不代表平台一定有接上這條線。

|編號|縮寫|來源與接線|
|---|---|---|
|11|MEI|機器外部中斷，本版 PLIC 僅連 S|
|3|MSI|機器軟體中斷，Firmware 的 CLINT msip|
|7|MTI|機器計時器，CLINT 的 mtime 與 mtimecmp 比較|
|9|SEI|監督者外部中斷，PLIC 匯集磁碟與 UART|
|1|SSI|監督者軟體中斷|
|5|STI|監督者計時器，Direct 計時器或韌體轉送|

中斷旗標為 0 時改查下表。

|事件|取指|讀取|寫入或 AMO|
|---|---|---|---|
|未對齊|0|4|6|
|Access Fault|1|5|7|
|Page Fault|12|13|15|

另有非法指令 2、斷點 3、U/S/M ECALL 8/9/11。非法指令可從 tval 看編碼，地址類錯誤可看故障地址。Workbench 停在原指令，Firmware 模式則執行韌體或核心的入口程式。

## 自我檢查

`scause=0x8000000000000009` 時，應先研究 S-mode ECALL 還是外部設備？

@answer 最高位是 1，所以是 supervisor external interrupt。沿著 PLIC 的 claim、裝置狀態、ACK 與 complete 檢查，不能只看編號 9。
