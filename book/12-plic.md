PLIC 外部中斷仲裁
UART 與磁碟共用一條監督者外部中斷通知。用兩個競爭來源說明優先序、門檻、領取與完成。
src/devices/plic.cpp include/wuwacp/devices/plic.hpp include/wuwacp/devices/mmio.hpp src/cpu/trap.cpp tests/plic.cpp
## 中斷號有兩個層次

磁碟是來源 1，UART 是來源 10。兩者都進入 PLIC（平台層級中斷控制器）。PLIC 向 Hart 送出的是 SEIP，CPU 進入 S 外部中斷時 scause 低位是 9。核心需再讀 claim 才知道來源編號。看到 9 不代表裝置 9 發出了中斷。

本版只有一個 supervisor context。context 是一組獨立的使能和門檻設定。裝置樹用 `interrupts-extended = <1 9>` 表示 phandle 1 的 CPU 中斷控制器接受第 9 類通知。

## 依位址操作仲裁器

基址 `0x0c000000`，以下偏移均用對齊的 32 位資料操作。ID 0 表示沒有可領取的來源。

|偏移|名稱|語意|
|---|---|---|
|4 × id|Priority|ID 1–31，值 0–7，0 表示停用優先序|
|0x1000|Pending|每個 bit 對應一個尚未領取的 ID|
|0x2000|Enable|允許此 context 看到哪些 ID，bit 0 忽略|
|0x200000|Threshold|最高優先序必須嚴格大於此值才送通知|
|0x200004|Claim / Complete|讀取領取一項，寫回 ID 完成處理|

## 同時有兩台裝置要求服務

假設 Enable=0x402，即 bit 1 和 bit 10。兩條線都拉高，兩者優先序相同且非零，先挑 ID 較小的磁碟。若把 UART 調高，則由 UART 先被領取。改變下方門檻，觀察通知與 claim 的差異。

@widget plic

@src src/devices/plic.cpp|unsigned Plic::select|12

## 一次完整中斷的時序

1. 裝置拉高來源線。PLIC 記錄 pending。來源線降回低電位不會自行取消已鎖存的要求。
2. 從 pending 且 enabled 的集合選出最高非零優先序。超過門檻時，Machine 將 SEIP 放入 mip。
3. Hart 依委派、sie 與身分決定是否進入 Trap。讀 claim 時，PLIC 清該 pending 並記住已領取。
4. 驅動操作來源裝置。例如從 UART 排空接收資料，或寫 VirtIO INTERRUPT_ACK。
5. 把 ID 寫回 complete。若來源仍高，要求可以再次進入 pending。

若缺少第 4 步，可能一直重進中斷。若缺少第 5 步，同一來源可能無法再次被領取。兩個錯誤的症狀相反。診斷時先核對 Guest 的 claims、handled、spurious，再看裝置是否還有未清事件。

## 自我檢查

最高優先序與 threshold 都為 2。此時輪詢 claim 能得到 ID 嗎？

@answer 可以。門檻控制通知，claim 不受其限制。仍須有啟用且優先序大於零的待處理來源。這是輪詢 claim 與等待外部 Trap 的重要差別。
