整數、分支與壓縮編碼
把 RISC-V 指令依資料流分類，辨認容易出錯的立即數、符號擴展、返回位址與載入寬度。
src/cpu/decoder.cpp src/cpu/executor.cpp include/wuwacp/cpu/executor.hpp tests/decoder_test.cpp tests/cpu_execute_test.cpp
## 從編碼取得運算元

RISC-V 將常用暫存器欄位放在固定位置，但立即數分散在不同位元。以下以 32 位指令為例，符號位通常是 bit 31。連接位元後再做符號擴展。位移最低位補零表示以兩個位元組為一個刻度。

|型別|立即數或關鍵欄位|代表指令|
|---|---|---|
|R|funct7、rs2、rs1、funct3、rd|ADD、SUB、SRA|
|I|31:20|ADDI、LD、JALR|
|S|31:25 接 11:7|SB、SH、SW、SD|
|B|31、7、30:25、11:8、0|BEQ、BNE、BLT、BGE、BLTU、BGEU|
|U|31:12 後接十二個零|LUI、AUIPC|
|J|31、19:12、20、30:21、0|JAL|

例如從 `0x1008` 跳回 `0x1000`，B 型的有效位移為 −8。目標用目前 PC 加上位移。條件不成立才用 PC 加指令長度。若先把 PC 加 4 再做位移，迴圈每次會跳錯一條。

## 算術結果與解讀

|指令族|輸出語意|
|---|---|
|ADD、ADDI、SUB|低 64 位，整數溢位不另產生 Trap|
|SLT、SLTI、SLTU、SLTIU|比較後寫 0 或 1。U 選擇無號比較，I 型立即數仍先符號擴展|
|AND、OR、XOR 及立即數形式|對應位元的布林運算|
|SLL、SRL、SRA 及立即數形式|左移、補零右移、保留符號右移。RV64 暫存器移位量用低 6 位|
|ADDIW、ADDW、SUBW 及 W 移位|只保留 32 位結果，再符號擴展到 64 位。W 移位量用低 5 位|

計算 `0x000000007fffffff + 1`，ADD 得到 `0x0000000080000000`，ADDW 得到 `0xffffffff80000000`。兩者低 32 位相同，但下一條有號分支的方向可能不同。

## 程式計數器可以怎麼變

LUI 形成高位常數。AUIPC 把同樣形式的值加到目前 PC，常與後面的低位加法組成位置相對地址。JAL 將返回地址寫入 rd，跳到 PC 加位移。JALR 使用舊 rs1 加立即數，並清除目標 bit 0。即使 rd 和 rs1 相同，也要先取得舊值。

@src src/cpu/executor.cpp|case Opcode::Jalr:|8

## 資料寬度由指令指定

有效地址由 rs1 加立即數得到。LB、LH、LW 分別讀 1、2、4 bytes 後做符號擴展。LBU、LHU、LWU 補零。LD 讀完整 8 bytes。SB、SH、SW、SD 只取 rs2 低端對應寬度。例子中的位元組 `80` 經 LB 變成 `0xffffffffffffff80`，經 LBU 則是 `0x80`。

## 壓縮指令與虛擬指令

壓縮指令是真的兩個位元組。某些格式將 3 位暫存器欄位加 8，選用 x8–x15。`c.addi` 展開成來源等於目的的加法。`c.j` 使用 x0 作為 JAL 的目的。相對地，`li`、`ret`、`mv` 是組譯器寫法，可能展開成不同的指令。檢查 PC 時請看反組譯的實際長度。

FENCE 與 FENCE.I 在目前單 Hart、無指令快取的同步模型中前進 PC。這樣的測試無法證明多核心記憶體排序。

## 自我檢查

從奇數地址 `0x1003` 執行 JALR，參數 rs1=0x1003、立即數為零，實際能跳到哪裡？

@answer 如果指令本身的 PC 就是奇數，會在取指前失敗。若只有 rs1 是 0x1003 而指令位於合法 PC，JALR 才會計算出目標 0x1002。
