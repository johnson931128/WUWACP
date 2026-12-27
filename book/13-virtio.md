VirtIO MMIO 與裝置協商
虛擬硬碟在主機上只是一份檔案。開機程式不知道檔案放在哪個資料夾，它怎麼跟這顆硬碟說話？
src/devices/virtio_block.cpp include/wuwacp/devices/virtio_block.hpp include/wuwacp/devices/mmio.hpp src/device_tree.cpp
## 開機程式第一次遇到硬碟

在 Windows 上，你可能看到 `boot.img`。在虛擬電腦裡，開機程式看到的卻是一個可以讀寫許多小區塊的裝置。這些區塊叫磁區，編號從 0 開始，每區 512 個位元組。主機上的檔案路徑只有模擬器需要知道。

雙方必須對「你是哪一種裝置」「資料要放在哪裡」「什麼時候算完成」有共同約定。這套給虛擬裝置用的約定叫 **VirtIO**。本機透過特定位址讀寫裝置設定，跟第 7 章寫 UART 的方法相同。兩邊能共用同一塊 RAM，所以大批資料可以放在 RAM 裡，只用少量裝置讀寫來傳達位置和進度。

開機程式第一次要讀磁碟，先做四件事。

1. **認出裝置。** 讀一個約定好的辨識數字（Magic），再讀版本和裝置種類。空插槽也可能回應前兩項，所以要看到裝置種類為 2，才能確認是區塊裝置。
2. **談好功能。** 裝置列出會做的事，驅動選出雙方都會的部分，寫回去，再讀回確認。例如能否要求把暫存的磁碟寫入同步到主機檔案。這一來一回叫功能協商。
3. **交代工作區在哪裡。** 驅動先在 RAM 劃出三塊空間，分別放資料位置清單、等著處理的工作和已完成的工作。把它們各自的起點與佇列大小告訴裝置。
4. **宣告準備完成。** 這時雙方才知道用哪種格式、去哪裡找請求。即使做到這裡，磁碟第 0 區的資料也還沒讀出來。

下一章會把第一筆工作填進這三塊空間。現在讀表格時，可以先找 `DeviceID`、`QueueReady`、`Status`，它們分別回答「你是誰」「放工作的地方準備好了嗎」「雙方談到哪一步了」。

@deeper

## 裝置與傳輸協定分工

VirtIO 定義驅動和虛擬裝置溝通的規則。這裡用 MMIO 暫存器做識別、配置與通知，用 Guest RAM 的 split virtqueue 傳送大量資料。Block 裝置解讀磁區。WUFS 的檔案名稱、目錄與日誌仍由 Guest 自己解讀。

實機型態可不同。本平台使用現代 MMIO version 2、單一 split queue、最多 128 個直接描述符。第 0 槽基址 `0x10001000`，每槽間距 0x1000。Firmware 還映射七個空槽。它們回傳識別字和版本，但裝置 ID 是零。這讓 Flash Loader 能掃過所有槽位。

## 暫存器契約

全部是相對槽位的 32 位偏移。欄位中的高低兩半各自佔一個 word。

|偏移|欄位|本版內容或行為|
|---|---|---|
|0x000、004、008、00c|Magic、Version、DeviceID、VendorID|0x74726976、2、2、0x41575557|
|0x010、014|DeviceFeatures、Sel|選 0 讀 bit 9 FLUSH，選 1 讀 bit 0 VERSION_1|
|0x020、024|DriverFeatures、Sel|寫回同意採用的各半功能|
|0x030、034、038|QueueSel、NumMax、Num|選第 0 個佇列，讀上限，寫實際長度 N|
|0x044、050|QueueReady、QueueNotify|宣告配置完成，寫佇列編號 0 通知|
|0x060、064|InterruptStatus、InterruptACK|讀原因，對應位寫 1 清除|
|0x070|Status|握手狀態，寫零重置|
|0x080、084|QueueDesc|描述符表的實體地址|
|0x090、094|QueueDriver|可用環的實體地址|
|0x0a0、0a4|QueueDevice|完成環的實體地址|
|0x100、104|Capacity|低、高半合成磁區數，每區 512 bytes|

## 逐步完成握手

@flow 0 重置|1 ACKNOWLEDGE|3 DRIVER|11 FEATURES_OK|設定佇列|15 DRIVER_OK

這張圖的狀態值都是十進位。驅動通常先寫 0 並等讀回 0，接著累加 ACKNOWLEDGE 與 DRIVER。讀裝置功能後，驅動在高半寫 1 表示 VERSION_1，在低半可寫 `0x200` 接受 FLUSH。設定 FEATURES_OK 後要讀回確認。本版不接受未知低半位元或缺少高半的版本位。

以 N=8 為例，設定 QueueNum、三個地址的低高半，最後 QueueReady=1。N 必須非零、是 2 的次方且不超過上限。地址對齊與範圍會在 notify 時檢查。驅動最後加入 DRIVER_OK。若佇列已 ready，本版不再接受任意覆寫其大小或地址。

@src src/devices/virtio_block.cpp|v & 0x8f;|5

## 為何要重置兩次

開機期間 Flash Loader 與核心會先後接手同一顆磁碟。前者在自己的工作 RAM 建描述符。核心若沿用舊 descriptor address，就可能將結果寫入已改作他用的 RAM。重置可清除游標、功能選擇、IRQ 和共享地址，磁碟檔案內容不會跟著歸零。

本端點只是 VirtIO 1.2 的一部分。未協商 packed ring、indirect descriptors 或多佇列。寄存器 handshake 成功並不表示任意驅動送來的描述符排列都能被處理。

## 自我檢查

讀到 Magic 和 Version 都正確，是否已找到唯一的磁碟？

@answer 還要讀 DeviceID。空槽回 0，Block 為 2。這一版 WUWAOS Flash Loader 要掃描八槽並確認只有一顆符合條件的裝置。
