Virtqueue、DMA 與磁碟完成
在紙上組出一筆讀取第 7 號磁區的請求，算出描述符、檔案偏移與完成長度，再追蹤錯誤回報。
src/devices/virtio_block.cpp src/memory/ram.cpp tests/block.cpp
## 三塊共享記憶體

驅動和裝置交換的是 Guest 實體地址。裝置先確認地址不低於 RAM base，減去基址後再以剩餘空間驗證長度。整個區間通過檢查，才取得限長的 byte span。這是 Guest DMA 與 Host 檔案系統之間的邊界。

|結構|對齊|本版存取的最小長度|N=8|
|---|---|---|---|
|Descriptor table|16|16N|128 bytes|
|Available ring|2|4 + 2N|20 bytes|
|Used ring|4|4 + 8N|68 bytes|

每個描述符依序有 64 位地址、32 位長度、16 位 flags 和 16 位 next。bit 0 NEXT 表示繼續走，bit 1 WRITE 表示**裝置有權寫入**。讀磁碟時資料緩衝區必須允許裝置寫入，方向要站在裝置這邊判斷。

## 一次成功讀取

假設描述符表在 `0x81000000`，可用環在 `0x81000100`，完成環在 `0x81000200`。三者互不重疊。設定以下三項，其餘暫時不用。

|索引|地址|長度|flags|next|作用|
|---|---|---|---|---|---|
|0|0x81000400|16|1|1|type=0、reserved=0、sector=7|
|1|0x81000800|512|3|2|裝置填入資料|
|2|0x81000c00|1|2|忽略|裝置填入狀態|

驅動把 head=0 放到 available 的 ring[0]，將 idx 由 0 推進到 1，再寫 QueueNotify=0。裝置從描述符 0 走到 2，驗證方向與範圍後，將 Host 檔案位置設成 `7 × 512 = 3584`。讀入 512 bytes、寫一個成功狀態 byte。used[0].id 為 0，len 為 **513**，used.idx 變成 1。

@flow Driver 發佈 head|Notify|驗證鏈與 DMA|磁區 I/O|寫 used 與狀態|通知 PLIC

## 環為什麼要有兩種索引

`cursor` 是裝置已消費數量，available.idx 是驅動已發布數量。兩者皆為 16 位。若 cursor=65535 而 idx=1，按 16 位減法還有兩筆。對 N=8 來說，下一個槽位依序是 7、0。若差值大於 N，驅動已經越過可供驗證的範圍。

@src src/devices/virtio_block.cpp|bool VirtioBlock::notify|23

本版在 notify 呼叫內同步完成處理。完成後若 available.flags 的低位沒有要求抑制通知，IRQ bit 0 置位。Guest 讀取 used 與狀態後清裝置中斷，再完成 PLIC 的來源。

## 寫入、同步與失敗語意

- **OUT，type 1**。裝置讀取 Guest 資料，寫磁碟。成功時只寫狀態 byte，所以完成長度為 1。
- **FLUSH，type 4**。需先協商功能，只有 header 與 status。執行 fflush，再依平台呼叫 _commit 或 fsync。這只表示 Host 同步呼叫的結果，沒有做實體拔電測試。
- **請求錯誤**。狀態 0 成功、1 I/O 錯誤、2 不支援。總資料長度須非零、整除 512、不超過 128 MiB，並在容量內。
- **結構錯誤**。無效地址、循環或越界的鏈、方向不符等可能無法安全回填狀態。裝置設 NEEDS_RESET 和設定變更中斷，不能假裝完成。走訪次數上限是 N。

## 自我檢查

磁碟大小 16 MiB。從 sector 32767 讀取 1024 bytes，結果如何？

@answer 總共 32768 個磁區，從最後一個磁區起僅剩一個。兩磁區請求會回 I/O 錯誤。檢查使用「要求數量大於容量減起點」，避免直接相加而溢位。
