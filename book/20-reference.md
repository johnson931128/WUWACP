查表篇︱指令、CSR 與例外
從組語助記符、CSR 編號或 Trap 原因反查原始碼。所有表格以本書固定的原始碼版本產生。
src/cpu/decoder.cpp src/cpu/executor.cpp include/wuwacp/cpu/csr.hpp include/wuwacp/cpu/exception.hpp docs/ARCHITECTURE.md
## 如何查閱

本書以 WUWACP 單 Hart 的實作為準。核對架構定義時，請查 [RISC-V ISA](https://docs.riscv.org/reference/isa/index.html)、[PLIC](https://docs.riscv.org/reference/plic/index.html)、[VirtIO 1.2](https://docs.oasis-open.org/virtio/virtio/v1.2/virtio-v1.2.html) 以及 [SBI](https://github.com/riscv-non-isa/riscv-sbi-doc)。規格允許的選項可能超過本平台。要確認一個行為，請同時檢查解碼條件、執行函式與相關測試。

## 指令索引

按助記符排序。第一欄連到解碼器的名稱表，第二欄連到執行分派。壓縮指令展開後可能共用相同操作。組譯器的別名也可能沒有獨立項目，例如 ret 可用 jalr 表達。名稱表本身無法證明所有編碼或權限情境都已驗證。

@opcodes

## CSR 編號

列出 csr.hpp 中具名的 12 位地址常數。權限欄位顯示編碼要求的最低層級，還要套用第 5 章的計數器、委派與狀態限制。編碼允許寫入的暫存器仍可有唯讀位元。PMP 的區間另由 pmp.cpp 處理，RV64 使用 pmpcfg0、pmpcfg2 與 pmpaddr0 至 pmpaddr15。

@csrs

## 同步例外

先確認 cause 的 bit 63 為零。非零時請查第 6 章中斷表。取指類先看 EPC 與 tval 是否相差兩個 bytes，資料類先還原有效位址，再依對齊、頁表與實體端點逐層追查。

@exceptions

## 常用術語

|術語|在本書的含義|
|---|---|
|XLEN、Hart|整數暫存器位寬、本機唯一的硬體執行緒|
|PC、EPC|下一條取指位置、Trap 保存的返回位置|
|retire、slot|成功完成一條指令、模擬器的一次執行機會|
|VA、PA、offset|虛擬位址、實體位址、相對於頁或裝置基址的距離|
|VPN、PPN、PTE|虛擬頁號、實體頁號、頁表項|
|MMIO、DMA|CPU 以位址操作裝置、裝置按實體地址搬移資料|
|IRQ、pending、claim|中斷請求、待服務狀態、控制器交出一個來源|
|FIFO、ring|先進先出佇列、以索引循環使用的固定陣列|
|SBI、FDT|監督者服務介面、攤平的硬體描述樹|
|ELF、WUFS|可執行檔容器、WUWAOS 使用的檔案系統|

## 實作檔案地圖

由公開介面追到實作。部分模組共用標頭，例如 trap.cpp 實作 Hart 的成員。章末也列出與主題對應的獨立測試。

@files
