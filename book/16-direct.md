裝置樹與 Direct Boot
核心如何得知可用記憶體、計時頻率與中斷接線？拆開 a1 指向的二進位資料，再跟一次設定期限的 SBI 呼叫。
src/device_tree.cpp include/wuwacp/device_tree.hpp src/direct_boot.cpp src/machine.cpp tests/machine_test.cpp
## 三類交接資料

Direct 模式將核心 ELF 載入 128 MiB RAM，頂部 2 MiB 留給裝置樹。以 WUWAOS 為例，PC 為 `0x80200000`。a0 是 Hart ID 0，a1 是 `0x87e00000`。這兩個值傳遞「我是誰」與「硬體資訊在哪裡」。第三類資料是 CPU 本身的初始狀態。

@src src/machine.cpp|hart_.write_register(11, ram_base|7

核心從 S-mode 開始。`medeleg=0xb1ff` 保留 S ECALL 給上層處理，`mideleg=0x222` 指派監督者的三種中斷，`mcounteren=7` 開放三個計數器的下層存取。中斷仍須由核心設定向量和開關。

## 讀一棵攤平的樹

FDT 是 Flattened Device Tree，DTB 是傳遞它的二進位檔。依 [DTSpec 二進位格式](https://devicetree-specification.readthedocs.io/en/stable/flattened-format.html)，欄位使用大端序。從記憶體依序讀到 `d0 0d fe ed` 代表 magic `0xd00dfeed`。若直接以 Guest 的 LW 讀取，低位在前會得到 `0xedfe0dd0`，需轉換端序。

@src src/device_tree.cpp|for (auto v : {0xd00dfeedu|7

此處 n 是結構區長度，s 是字串區長度。前 40 bytes 為 header，接著 16 bytes 是結束保留清單的零值對。結構區從 56 開始，使用開始節點、屬性、結束節點與結束標記。屬性名稱以字串表偏移參照。解析時先核對 totalsize，再依區段邊界走訪。

|節點|關鍵資訊|消費者|
|---|---|---|
|memory|基址 0x80000000，長度 0x08000000|實體頁配置器|
|cpus / cpu@0|10 MHz、rv64imac_zicsr_zifencei、Sv39|時間換算、CPU 初始化|
|CPU interrupt-controller|phandle 1|PLIC、CLINT 的目的端|
|plic@c000000|phandle 2，31 個來源，連到 1 的 IRQ 9|外部中斷驅動|
|uart@10000000|ns16550a、3686400 Hz、父節點 2 的來源 10|序列埠驅動|
|virtio@10001000|有磁碟才宣告，父節點 2 的來源 1|磁碟驅動|
|clint@2000000|僅 Firmware，連到 1 的 IRQ 3 與 7|M-mode 韌體|

phandle 是樹中的識別碼。以 UART 為例，10 是 PLIC 內部來源號，9 是 CPU 的外部中斷原因碼。查表的兩次跳轉說明了為何 `scause` 不能直接當裝置號。

## 一次 S-mode ECALL

SBI 是監督者向更高權限環境請求服務的介面。Direct 只提供以下小集合。a7 放擴充編號，a6 放功能號，a0 傳入第一個參數。返回時 a0 放錯誤碼、a1 放結果。

@src src/direct_boot.cpp|void direct_sbi|17

BASE 的編號是 `0x10`，功能 0 回傳 2，表示版本 0.2。功能 3 探測 BASE 和 TIME，功能 1、2、4 至 6 回傳零值。TIME 的編號 `0x54494d45` 對應 ASCII 的 TIME，功能 0 設定絕對期限。其他組合回報 −2。服務結束後 PC 增加 4，U-mode ECALL 仍走 Guest 的例外路徑。

## 自我檢查

目前時間為 30000 ticks，想在 2 ms 後觸發計時器，a0 應填多少？

@answer 10 MHz 每毫秒前進 10000 ticks。絕對期限為 30000 + 20000 = 50000。若填 20000 就已經過期。
