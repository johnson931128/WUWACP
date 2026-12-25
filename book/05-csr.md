特權模式與 CSR
用一次被拒絕的 CSR 存取，了解 M、S、U 的權限邊界，以及同一份硬體狀態為什麼有不同觀察視窗。
include/wuwacp/cpu/csr.hpp src/cpu/csr.cpp src/cpu/executor.cpp tests/csr.cpp
## 同一顆 CPU 的三種身分

M（Machine）負責平台韌體，S（Supervisor）負責作業系統核心，U（User）執行使用者程式。這是 Hart 當下的執行權限，分別編碼 3、1、0。切換權限不會替你把 31 個一般暫存器複製到別處。保存這些值的工作屬於 Guest 的 Trap 入口。

CSR 是控制與狀態暫存器。`csrr a0, sstatus` 使用指令裡的 12 位地址選擇控制暫存器，不經 RAM 或匯流排。`csrr` 是 `csrrs a0,sstatus,x0` 的組語別名。

## CSR 的存取順序

1. 先用地址 bit 9:8 判斷最低權限。U 嘗試讀 `0x300`（mstatus）會失敗。
2. 檢查額外限制。S 模式存取 satp 時，TVM 可以阻擋。低權限讀計數器也要通過 counteren。
3. 需要寫入時，bit 11:10 等於 3 代表唯讀。未實作的地址也不能任意讀成 0。
4. 執行個別 CSR 的遮罩、別名與合法值規則。只有成功後才提交目的暫存器與下一個 PC。

@src src/cpu/csr.cpp|bool CsrFile::allowed|13

|操作|新值|避免讀或寫的條件|
|---|---|---|
|CSRRW、CSRRWI|直接替換|rd=x0 時略過讀，仍會寫|
|CSRRS、CSRRSI|舊值 OR 遮罩|rs1 欄位為 x0 或立即數為 0 時只讀|
|CSRRC、CSRRCI|舊值 AND 遮罩反相|條件同上|

rs1 是 x5 且 x5 裡存零，仍然有寫入意圖。對唯讀 CSR 來說，這和編碼 rs1=x0 的結果不同。

## 常用暫存器對照

|S 地址|M 地址|關聯與用途|
|---|---|---|
|100 sstatus|300 mstatus|S 只看到部分欄位。SIE=bit 1、SPIE=5、SPP=8、SUM=18、MXR=19|
|104 sie|304 mie|中斷局部使能，S 只看到 mideleg 委派的位元|
|144 sip|344 mip|中斷待處理。S 側僅允許寫已委派的 SSIP|
|105 stvec|305 mtvec|Trap 入口基址與模式，bit 1 清零|
|140 sscratch|340 mscratch|軟體自用的暫存空間，常用來交換堆疊相關指標|
|141 sepc|341 mepc|返回 PC，最低位清零|
|142 scause、143 stval|342 mcause、343 mtval|原因碼與附加值|
|106 scounteren|306 mcounteren|僅保留低 3 位，依序控制 cycle、time、instret|
|180 satp|302 medeleg、303 mideleg|前者選頁表，後兩者分別委派例外和中斷，彼此不是別名|

表中的地址均為十六進位。mstatus 還有 MIE、MPIE、MPP、MPRV，以及限制 S 操作的 TVM、TW、TSR。`misa` 的擴充集合固定，寫入可成功但不改變。這是一種 WARL 行為，即允許軟體寫入候選值，但讀回的是實作支援的合法值。

## 三個容易混淆的計數

`0xc00 cycle` 和 `0xc02 instret` 對應 mcycle 與 minstret。本版兩者皆在指令退休時增長，若當條指令已寫該計數器便略過自增。`0xc01 time` 讀虛擬時鐘，連等待也會前進。U 要讀 time，mcounteren 與 scounteren 的 bit 1 都必須開啟。

## 自我檢查

S 模式把 sie 寫成全一，mideleg 為 `0x222`。哪些位元會透過 sie 讀到？

@answer 只有 bit 1、5、9，分別為軟體、計時器與外部的監督者中斷。是否真正進入 Trap 還取決於 pending、當前身分及全域開關。
