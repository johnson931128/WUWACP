裝置樹與 Direct Boot
核心剛開始執行，怎麼知道電腦有多少記憶體、鍵盤資料去哪裡拿？先看開機時交給它的那份清單。
src/device_tree.cpp include/wuwacp/device_tree.hpp src/direct_boot.cpp src/machine.cpp tests/machine_test.cpp
## 如果只把核心放進 RAM

核心是作業系統裡負責管理記憶體、分配處理器時間、操作裝置的部分。現在假設它的第一條指令已經能執行。它想印出「我啟動了」，至少得知道**這台機器用哪一種輸出裝置、送資料要寫到哪裡**。

如果把所有位址都寫死在核心裡，換一台配置不同的機器就可能出錯。一種常見的做法是讓開機環境整理一份硬體說明。這份說明像一棵樹。根代表整台機器，下一層列出處理器、記憶體、序列埠等項目，每項下面再列細節，這就是**裝置樹**。

想像你在序列埠項目讀到以下資料。這是為了閱讀方便而翻成中文的示意。

```text
序列埠
  種類          ns16550a
  起始位址      0x10000000
  負責通知誰    中斷控制器 2
  裝置編號      10
```

第一行幫忙選擇懂這種硬體的驅動程式。第二行讓驅動知道往哪裡送字。後兩行則告訴核心，哪一個控制器回報了哪個編號時，應該回來找這個驅動程式。這份說明本身不會傳送任何字元，真正處理讀寫的仍是[第 10 章的 UART](10-uart.html)。

為了讓核心找得到這份說明，開機環境把樹整理成一串能放進記憶體的資料。這種攤平的格式叫 FDT，存下來的那一整塊資料常稱為 DTB。開機時用暫存器 `a1` 把它的**起始位址**交給核心，這樣一個暫存器就能指向整份清單。

本章用 Direct（直接啟動）來看這件事。模擬器先放好核心、填好開機資訊，就讓核心開始工作。若核心需要向更高權限請求服務，雙方遵守的呼叫約定叫 SBI。本模式由模擬器提供少數服務，下一章改由實際執行的 OpenSBI 韌體接手。

@deeper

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
