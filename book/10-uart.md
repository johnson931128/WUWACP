UART 與終端機
從字元 A 的完整來回路徑，理解輪詢、接收佇列、中斷與具有副作用的讀取。
src/devices/uart.cpp include/wuwacp/devices/uart.hpp workbench/examples/uart_echo.s tests/uart.cpp
## 先讓兩端說同一種語言

UART 是序列埠。WUWACP 模擬其軟體可見的暫存器行為。Guest 操作 `0x10000000` 起的位址，Host 端只有接收佇列和輸出回呼。資料以 byte 傳遞，文字編碼和換行規則由兩端軟體決定。

@flow Host 輸入 0x41|RX FIFO|Guest LBU|Guest SB|TX sink|終端 A

## 暫存器速查

以下偏移都從 UART base 起算。端點只接受 byte 資料讀寫，指令取指或 16、32、64 位要求會失敗。DLAB 是 LCR 的 bit 7，決定前兩個地址的意義。

|偏移|讀取|寫入與副作用|
|---|---|---|
|0|RBR 取走一個 byte，空時回 0|THR 立即呼叫 sink 輸出|
|1|IER 接收中斷使能|只保留 bit 0|
|0、1，DLAB=1|除頻值低、高 byte|只更新除頻暫存，不輸出字元|
|2|IIR，有 RX 中斷回 4，否則回 1|FCR bit 1 會清空 RX|
|3、4|LCR、MCR|保存線路與數據機控制值|
|5|LSR 狀態，有資料 0x61，無資料 0x60|未提供寫入|
|6、7|MSR 固定零、SCR 暫存|僅 SCR 可讀寫|

LSR 的 bit 5、6 永遠設置，代表本模型沒有傳送排隊時間。bit 0 才是 RX 有資料。不能用資料暫存器回傳零判空，真正的 NUL 字元也是零。讀 LSR 不會動到 FIFO。

## 一段會回送的程式

```asm
    lui t0, 0x10000
poll:
    lbu t1, 5(t0)
    andi t1, t1, 1
    beqz t1, poll
    lbu t2, 0(t0)
    sb t2, 0(t0)
    ebreak
```

先算 `0x10000 << 12`，得到 UART 地址。若已注入字元 A，第一次 LBU 得 0x61，ANDI 後為 1，所以不跳。第二次 LBU 取到 0x41，FIFO 長度減一。最後的 SB 經相同偏移輸出 0x41。若 DLAB 還開著，同一段程式讀寫的是除頻值。

@src src/devices/uart.cpp|bool Uart::enqueue_rx|11

## Host 如何交付資料

接收容量為 16 bytes。`enqueue_rx` 先確認整批都放得下，否則原狀退回。環形佇列的尾端索引為 `(head + size) % capacity`。剩兩格時送三個字元不會偷偷吃掉前兩個。系統 CLI 會拆批，Workbench 則讓你等 Guest 先讀。

當 IER bit 0 開啟而 FIFO 非空，UART 拉高 IRQ 10。若 Guest 只看狀態而不讀 RBR，完成中斷後仍可能再收到通知。UART 的佇列與 PLIC 的 pending 是兩份分開的狀態。

## 自我檢查

用 `lw` 讀 UART 偏移 0，能一次取得四個字元嗎？

@answer 不行。Bus 保留原寬度，UART 拒絕這次交易，FIFO 保持不變。要逐次讀 byte，並先看 LSR。
