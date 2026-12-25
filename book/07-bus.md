實體匯流排、RAM 與 ROM
同一條 load，如何決定讀的是 RAM、唯讀 Flash 或有副作用的裝置？用位址區間和存取寬度推導路由。
include/wuwacp/memory/memory_interface.hpp src/memory/physical_bus.cpp src/memory/ram.cpp src/memory/rom.cpp tests/bus.cpp tests/ram.cpp
## 一筆要求需要四種資訊

一筆交易包含目標地址、類型、寬度，以及寫入時的值。MemoryInterface 提供 u8、u16、u32、u64 的讀寫方法。Fetch 與 Load 都是讀，但裝置可以只接受普通資料讀取。AMO 的讀取部分用 Store 類型檢查。傳回的 MemoryError 由 CPU 按原事件轉成例外。

`PhysicalBus` 使用區域表。每個區域存 base、size 和端點參照。登記時拒絕零長度、位址回繞與重疊。令 A 是交易起點，W 是寬度。先比較 `A >= base`、`W <= size`，再檢查 `A - base <= size - W`。這種寫法避免先計算 A+W 造成 64 位溢位。

@src src/memory/physical_bus.cpp|PhysicalBus::find_region|10

## 本版地址表

以下用半開區間表示。右端是第一個不在區域內的地址。裝置窗口的大小只限制路由，窗口內還有暫存器級別的規則。

|起點|排他終點|端點|適用模式|
|---|---|---|---|
|0x00001000|0x00002000|Reset ROM，4 KiB|Firmware|
|0x02000000|0x02010000|CLINT|Firmware|
|0x0c000000|0x0c400000|PLIC|兩種系統模式|
|0x10000000|0x10000100|UART，byte 存取|全部|
|0x10001000|0x10002000|VirtIO Block，第 0 槽|掛載磁碟時|
|0x10002000|0x10009000|其他七個空傳輸槽|Firmware|
|0x20000000|0x22000000|32 MiB 唯讀 Flash|Firmware|
|0x80000000|0x80100000|1 MiB RAM|Bare、Workbench|
|0x80000000|0x88000000|128 MiB RAM|Direct、Firmware|

`0x80200000` 是 RAM 中的核心入口，`0x87e00000` 是裝置樹的位置，兩者都沒有獨立裝置。

@widget bus

## 位元組如何組回數值

從 `0x80000008` 寫入 32 位 `0x12345678`，Bus 把地址換成 RAM 偏移 8。RAM 依序存 `78 56 34 12`。同一地址讀 u16 得 `0x5678`。若改從偏移 9 讀 u16，即使兩個 byte 都存在，仍因自然對齊而失敗。

RAM 允許取指與資料存取。Rom 只讀，並拒絕 Store 類型的讀取。Flash 使用同一個 Rom 實作，沒有擦除、寫入、磨損或斷電時序模型。

## 端點與除錯器

MMIO 是用記憶體位址操作裝置。UART 的偏移 0 可以取出下一個接收字元，所以除錯器若用普通 load 掃描整張位址圖，可能改變 Guest 的輸入。`Machine::read_ram` 只讀 RAM。磁碟 DMA 也只接受 RAM 範圍，但可依描述符寫入。

## 自我檢查

在裸機模式從 `0x800ffffc` 讀 8 bytes，會自動先讀 4 bytes 再讀下一個端點嗎？

@answer 不會。直接交給 Bus 時，完整要求跨出 1 MiB 邊界，得到 AccessFault。若從 CPU 經 MMU 發出，同一地址又不符合 8-byte 對齊，MMU 先報 Misaligned。判斷錯誤要標明觀察層。
