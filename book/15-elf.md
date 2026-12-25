從 ELF 到第一個字元
跟著 hello.elf 的兩段資料進入 RAM。從入口地址、零初始化和第一筆 UART 寫入，觀察載入器與 CPU 的分工。
src/elf_loader.cpp include/wuwacp/elf_loader.hpp tests/fixtures/hello.S tests/fixtures/hello.ld tests/elf_cli_test.py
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
