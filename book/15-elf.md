從 ELF 到第一個字元
下載一個程式檔後，為什麼不能把第一個位元組直接交給 CPU？從一個故意把第一條指令藏在後面的例子看起。
src/elf_loader.cpp include/wuwacp/elf_loader.hpp tests/fixtures/hello.S tests/fixtures/hello.ld tests/elf_cli_test.py
## 先讀說明，再擺放程式

你打開一本書，最前面可能是封面和目錄。目錄說「第一章在第 7 頁」。如果有人請你朗讀第一章，你會先查目錄，再翻到第 7 頁。

本章使用的 `hello.elf` 也有類似的安排。ELF 是一種約定好的檔案格式，把機器指令、資料和說明放在同一個檔案裡。負責按照說明把各部分放進記憶體的程式叫**載入器**（Loader）。讀這些說明時，特別留意三種位置。

|問題|本章範例|誰用這個數字|
|---|---|---|
|從檔案的哪裡開始複製第一段？|從開頭往後數 256 個位元組，也就是 `0x100`|載入器讀檔案|
|要把這段放到記憶體的哪裡？|`0x80000000`|載入器寫 RAM|
|CPU 從哪裡開始執行？|`0x80000002`|CPU 第一次取指令|

最後兩個數字只差 2。這是測試故意做的安排。記憶體最前面兩格放了會引發錯誤的指令。只有照著說明設定正確的**入口位址**，才能跳過它，執行真正的程式。

這個程式直接操作序列埠，沒有作業系統在中間幫忙，稱為「裸機程式」。跑成功後可以看到一句問候。想知道它如何印出字母，回頭看[第 3 章的 AB 迴圈](03-isa.html)，再把兩個字母換成整句話。

@deeper

## 先做一個可重現的實驗

在 WUWACP 根目錄使用 C++20 編譯器、CMake 和 Ninja。以下使用 Linux 命令，Windows 可在執行檔名稱後加 `.exe`。先把標準輸出和診斷分流。

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --target wuwacp
./build/release/wuwacp tests/fixtures/hello.elf 2>build/hello.log
readelf -h -l tests/fixtures/hello.elf
```

預期終端顯示 `Hello World!`，後面有一個 LF。診斷的關鍵數字是 `retired=74` 和 `pc=0x8000002e`。最後一條 `ebreak` 使 Bare 模式回報 Breakpoint，並停在該指令的位置。這個測試沒有啟動作業系統。

## Loader 的信任邊界

ELF 的 section 用來組織連結資訊。載入時要找的是 [Program Header](https://gabi.xinuos.com/elf/07-pheader.html) 描述的 segment。CLI 限制 ELF 檔案大小，載入器逐欄讀取小端序數字。先確認 64 bytes 檔頭、ELF64、RISC-V、靜態 ET_EXEC 以及每筆 56 bytes 的表格範圍。遇到 PT_INTERP 或 PT_DYNAMIC 就拒絕，因為本平台不提供動態連結器。

@flow 檢查檔頭|走訪 PT_LOAD|檢查區間與入口|建立 RAM 映像|reset 至 e_entry

|欄位|約束|防止的問題|
|---|---|---|
|p_offset、p_filesz|檔案能完整提供來源 bytes|截斷檔案讀越界|
|p_memsz|至少涵蓋 p_filesz|複製超過目的段|
|p_align|0、1 或 2 的冪，後者要求檔案偏移和地址同餘|段在頁內位置錯誤|
|p_paddr、p_vaddr|非空段兩者相同，依地址遞增且不重疊，位於可載入 RAM|重設時覆寫另一段或 DTB|
|e_entry|偶數且位於可執行段，檔案至少提供兩個入口 bytes|從 BSS 或資料段取第一條指令|

@src src/elf_loader.cpp|if (filesz > memsz|15

這些檢查保證載入範圍。入口處若是需要四個 bytes 的指令，後半的取指結果仍由 Hart 決定。段的 PF_X 用於驗證入口，平坦 RAM 沒有自動轉成按段保護的頁表。

## 用真實配置核算

`hello.elf` 的第一段從檔案 `0x100` 複製 50 bytes 到 `0x80000000`。最前面故意放了兩個 bytes 的 `unimp`。真正入口是 `0x80000002`。這讓忽略 e_entry 的實作一開始就出錯。

第二段從 `0x200` 複製 14 bytes 到 `0x80001000`，記憶體大小為 24。差額 10 包含兩個對齊 bytes 和八個 scratch bytes。先建全零映像、再複製有檔案內容的區段，就得到所需的初值。

@src tests/fixtures/hello.S|_start:|13

程式先讀 scratch。非零就進入失敗分支。接著 LBU 把字串第一個 byte `0x48` 放入 t2，SB 對 UART 寫一次，指標加一。遇到 NUL 時不傳送該 byte。這個實驗同時覆蓋入口、資料段、BSS、條件分支、位元組交易與停止條件。

## 自我檢查

把第二段的 p_filesz 改成 25，p_memsz 仍為 24，第一個失敗點在哪裡？

@answer Loader 在建立可執行映像時拒絕該段。Guest 還沒有取指，因此不會留下 Guest Trap。
