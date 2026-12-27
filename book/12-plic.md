PLIC 外部中斷仲裁
鍵盤有新字，磁碟也剛讀完。兩個裝置同時要求注意，CPU 怎麼知道先處理誰？
src/devices/plic.cpp include/wuwacp/devices/plic.hpp include/wuwacp/devices/mmio.hpp src/cpu/trap.cpp tests/plic.cpp
## 通知裡為什麼沒有那個字？

沿用前面的 A。收到字元後，65 還放在 UART 的接收區。UART 同時向外報告「我有資料」。這條請求叫 IRQ。**通知傳遞的是有事要處理，真正的資料留在原裝置。**

假設這時磁碟讀取也完成了。負責收集各裝置請求、選出下一個該服務誰的硬體叫 PLIC。選擇順序這件事叫「仲裁」。把下面的例子代入互動算例，就能看到結果。

1. 兩個裝置都啟用，磁碟編號 1、UART 編號 10。它們都提出請求，控制器分別記下一個待處理標記（pending）。
2. 假設磁碟優先序是 2，UART 是 3，通知門檻是 1。3 比較大，也高於門檻，控制器就向 CPU 發出外部中斷通知。
3. 核心收到通知後讀取「領取」欄（claim），得到 10。控制器記下這個要求已有人處理。重讀這一欄可能領到別的要求。
4. 核心知道 10 代表 UART，才去 UART 取出 65。負責跟這個裝置打交道的那段軟體叫**驅動程式**。
5. 驅動處理完，核心將 10 寫回「完成」欄（complete）。這表示本次服務結束。磁碟那筆還在等，後續可以繼續領取。

把門檻改成 3，最高優先序剛好等於門檻。這時控制器不會主動通知 CPU，核心如果自己去讀領取欄，仍然能得到 10。門檻和領取各自控制哪一步，是本章最值得試的地方。

@deeper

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
