const handbook = [
 [
  "book/01-machine.html#s1",
  "01  從一台電腦看懂 Machine",
  "先分清兩台電腦",
  "你在 Windows 執行 wuwacp.exe 。Windows 與真正執行 C++ 的處理器合稱 Host（主機） 。這個行程在自己的記憶體裡維護另一台電腦的狀態。它有 RISC-V 的程式計數器、暫存器、RAM 和裝置。執行在裡面的程式，例如 WUWAOS，稱為 Guest（客體） 。 假設 Guest 執行 sb t1, 0(t0) ，而 t0 存著 0x10000000 。這個地址只在 Guest 實體位址圖中有意義。C++ 不會把它轉成 Windows 指標。它將位址、值與寬度交給記憶體介面，逐層抵達 UART，最後由 Host 提供的輸出函式顯示一個字元。 FIG. 01 / FIRMWARE MODE Physical Bus Hart RV64IMAC MMU Sv39 / PMP RAM 128 MiB CLINT Timer / IPI UART IRQ 10 VirtIO IRQ 1 PLIC SEIP ↑ IRQ 實線為存取路徑，虛線為中斷。點選節點閱讀各章。圖中省略 ROM、Flash 與 DMA 回程。 圖中的實線表示要求的去向。反向通知另走中斷路徑。磁碟可透過 DMA 直接存取 Guest RAM。這兩條路都不需要 Guest 重新執行一條資料搬運指令。"
 ],
 [
  "book/01-machine.html#s2",
  "01  從一台電腦看懂 Machine",
  "誰保存哪些狀態",
  "物件 輸入 擁有或更新的狀態 Machine 映像、模式、輸出函式、磁碟路徑 Hart、平台實例、最後一次 step 結果 Hart 一個 MemoryInterface PC、32 個整數暫存器、CSR、原子保留、等待狀態 Platform 配置與裝置映像 RAM、ROM、Bus、UART、Timer、CLINT、PLIC、選用的 Block Mmu Bus 與 CSR 的參照 依當下控制位重新走訪頁表，不保留翻譯快取 前端 Host 鍵盤、檔案與選項 終端輸出、執行預算或 Workbench 顯示紀錄 Platform 是 Machine 的私有結構。Bus 保存端點參照，沒有接管裝置所有權。物件配置後，裝置地址必須有效直到 Bus 不再使用。這也解釋了為什麼 Machine 禁止複製，重置時清理原物件而不隨意搬移它們。"
 ],
 [
  "book/01-machine.html#s3",
  "01  從一台電腦看懂 Machine",
  "從建立到第一次取指",
  "前端先解析輸入。裸機和 Direct 讀 ELF，Firmware 讀原始韌體與 Flash。 平台建立裝置並登記實體位址區間。配置錯誤在第一條指令之前回報。 reset() 還原 RAM 映像、清除 UART 接收狀態與 CPU 狀態。系統模式另初始化中斷控制器、磁碟傳輸狀態及裝置樹。 run(budget) 開始逐次推進。回傳值是成功完成的指令數。 src/machine.cpp L130–143 ↗ unsigned Machine::run(unsigned budget) { Mmu mmu(platform_->bus, hart_.csrs()); unsigned retired = 0; for (unsigned attempts = 0; attempts < budget; ++attempts) { if (!platform_->system && last_ && !last_->retired()) break; auto &c = hart_.csrs(); auto &timer = platform_->timer; if (platform_->mode == BootMode::Firmware) platform_->clint.tick(c); else timer.tick(c); if (platform_->system) { auto &plic = platform_->plic; 執行槽位 是這個迴圈的一次嘗試。每個槽位先推進時間。若 CPU 正在等中斷，可能只更新時鐘。若已有可接收的中斷，CPU 會改變控制流。只有真的進入 Hart::step 且成功才增加 retired。retired 也叫「退休指令數」，表示效果已完成的指令數。"
 ],
 [
  "book/01-machine.html#s4",
  "01  從一台電腦看懂 Machine",
  "三種啟動契約",
  "模式 初始狀態 誰處理例外 適用場景 Bare 1 MiB，M，預設 RAM 起點或 ELF entry 遇 Trap 停下供觀察 組語、裸機 ELF Direct 128 MiB，S，核心 ELF entry Guest Trap，S 態 ECALL 由最小 SBI 接手 核心開發 Firmware 128 MiB，M，PC = 0x1000 Guest Trap，OpenSBI 也在 Guest 執行 完整磁碟開機 在 Bare 模式，執行 ebreak 後再次 Run 仍停在原處。系統模式則可前往處理常式。磁碟重置只清除傳輸狀態，已寫入的檔案內容保留。"
 ],
 [
  "book/01-machine.html#s5",
  "01  從一台電腦看懂 Machine",
  "自我檢查",
  "如果 run(100) 回傳 63，是否代表模擬器漏掉 37 條指令？ 展開解答 不一定。先看模式。Bare 可能提前遇到 Trap。系統模式可能經歷中斷進入、同步例外或 WFI 等待。沒有每個槽位的事件紀錄，單憑差額不能反推出唯一原因。"
 ],
 [
  "book/02-hart.html#s1",
  "02  一條指令的一生",
  "Hart 是什麼",
  "Hart 是一條能獨立執行指令的硬體執行緒。WUWACP 目前只有 hart 0。它只有一份正在運作的 PC 和 GPR。WUWAOS 可以有多個行程，因為排程器會把暫時不用的暫存器保存到 Guest RAM，稍後再還原。 名稱 用途 追蹤程式時的問題 PC 下一次要取指的位置 這次跳轉的目標在哪裡？ x0 / zero 永遠讀到零，寫入忽略 這條指令仍會產生其他副作用嗎？ x1 / ra、x2 / sp 返回地址與堆疊指標 函式如何返回，區域資料放在哪裡？ x5–x7 / t0–t2 暫存值 哪個暫存器存裝置地址？ x10–x17 / a0–a7 參數與回傳值 是一般函式呼叫、開機交接，還是 ECALL？"
 ],
 [
  "book/02-hart.html#s2",
  "02  一條指令的一生",
  "先讀 16 位元的原因",
  "PC 必須是偶數。因為支援 C 壓縮指令，硬體先呼叫 read_u16(PC, Fetch) 。低兩位不為 11 時，使用 16 位解碼器。其餘路徑再讀 PC+2 的半字，組成 raw = low | (high << 16) ，交給 32 位解碼器。本版本不支援更長指令。 PC 與對齊檢查 讀低 16 位 必要時讀高 16 位 建立 DecodedInstruction 執行與更新 PC 以 PC = 0x1ffe 為例，下一頁從 0x2000 開始。如果此處是 16 位指令，下一頁尚未映射也可以完成這一步。如果是 32 位指令，讀第二個半字時可能缺頁。此時原指令地址是 0x1ffe ，故障地址是 0x2000 。兩個數值都必須保留下來。 src/cpu/hart.cpp L131–145 ↗ const std::uint64_t high_addr = fetch_pc + 2ULL; const auto high_half = memory.read_u16(high_addr, AccessType::Fetch); if (!high_half.ok()) { clear_reservation(); return make_trap_result( fetch_pc, 0, 0, std::nullopt, TrapInfo{map_fetch_error(high_half.error), high_addr} ); } raw = static_cast<std::uint32_t>(low_half.value) | (static_cast<std::uint32_t>(high_half.value) << 16);"
 ],
 [
  "book/02-hart.html#s3",
  "02  一條指令的一生",
  "拆解 ADDI",
  "機器碼 0x02a00513 以小端序存成 13 05 a0 02 。依 I 型格式，低 7 位是 opcode，接著是目的暫存器 rd、功能碼 funct3、來源 rs1 與 12 位立即數。將立即數從 12 位符號擴展到 64 位後加到來源值，最後只留下 64 位。 addi a0, zero, 42 的 rs1 是 x0，輸入必然為零。若 PC 原本是 0x80000000 ，成功後 x10 變成 0x2a ，PC 變成 0x80000004 。把 rd 換成 x0 時，指令仍然完成，PC 照常前進。"
 ],
 [
  "book/02-hart.html#s4",
  "02  一條指令的一生",
  "取指以後的共同介面",
  "DecodedInstruction 把原始位元轉成操作碼、暫存器欄位、立即數、長度等。16 位與 32 位的同義操作可以交給同一個 executor。長度仍取原始編碼，否則壓縮指令每次都會多跳兩個位元組。 StepResult 帶回指令原 PC、raw、長度、可用的解碼資料、狀態和可選 Trap。取指還沒讀全便失敗時，不能把 raw 的零當成從 RAM 讀到的非法編碼。例外入口由 Machine 在這一步之後決定。"
 ],
 [
  "book/02-hart.html#s5",
  "02  一條指令的一生",
  "自我檢查",
  "若把 lw x0,0(t0) 的寫回丟棄，可以連讀取都略過嗎？ 展開解答 不行。讀取仍可能引發地址錯誤、缺頁或裝置副作用。x0 的不變量只限制暫存器寫回。"
 ],
 [
  "book/03-isa.html#s1",
  "03  整數、分支與壓縮編碼",
  "從編碼取得運算元",
  "RISC-V 將常用暫存器欄位放在固定位置，但立即數分散在不同位元。以下以 32 位指令為例，符號位通常是 bit 31。連接位元後再做符號擴展。位移最低位補零表示以兩個位元組為一個刻度。 型別 立即數或關鍵欄位 代表指令 R funct7、rs2、rs1、funct3、rd ADD、SUB、SRA I 31:20 ADDI、LD、JALR S 31:25 接 11:7 SB、SH、SW、SD B 31、7、30:25、11:8、0 BEQ、BNE、BLT、BGE、BLTU、BGEU U 31:12 後接十二個零 LUI、AUIPC J 31、19:12、20、30:21、0 JAL 例如從 0x1008 跳回 0x1000 ，B 型的有效位移為 −8。目標用目前 PC 加上位移。條件不成立才用 PC 加指令長度。若先把 PC 加 4 再做位移，迴圈每次會跳錯一條。"
 ],
 [
  "book/03-isa.html#s2",
  "03  整數、分支與壓縮編碼",
  "算術結果與解讀",
  "指令族 輸出語意 ADD、ADDI、SUB 低 64 位，整數溢位不另產生 Trap SLT、SLTI、SLTU、SLTIU 比較後寫 0 或 1。U 選擇無號比較，I 型立即數仍先符號擴展 AND、OR、XOR 及立即數形式 對應位元的布林運算 SLL、SRL、SRA 及立即數形式 左移、補零右移、保留符號右移。RV64 暫存器移位量用低 6 位 ADDIW、ADDW、SUBW 及 W 移位 只保留 32 位結果，再符號擴展到 64 位。W 移位量用低 5 位 計算 0x000000007fffffff + 1 ，ADD 得到 0x0000000080000000 ，ADDW 得到 0xffffffff80000000 。兩者低 32 位相同，但下一條有號分支的方向可能不同。"
 ],
 [
  "book/03-isa.html#s3",
  "03  整數、分支與壓縮編碼",
  "程式計數器可以怎麼變",
  "LUI 形成高位常數。AUIPC 把同樣形式的值加到目前 PC，常與後面的低位加法組成位置相對地址。JAL 將返回地址寫入 rd，跳到 PC 加位移。JALR 使用舊 rs1 加立即數，並清除目標 bit 0。即使 rd 和 rs1 相同，也要先取得舊值。 src/cpu/executor.cpp L392–399 ↗ case Opcode::Jalr: { // Read rs1 before writing rd (important when rd == rs1), and clear bit 0 per spec. const std::uint64_t target = (rs1_val + imm_u) & ~1ULL; hart.write_register(inst.rd, next_pc); hart.set_pc(target); return std::nullopt; }"
 ],
 [
  "book/03-isa.html#s4",
  "03  整數、分支與壓縮編碼",
  "資料寬度由指令指定",
  "有效地址由 rs1 加立即數得到。LB、LH、LW 分別讀 1、2、4 bytes 後做符號擴展。LBU、LHU、LWU 補零。LD 讀完整 8 bytes。SB、SH、SW、SD 只取 rs2 低端對應寬度。例子中的位元組 80 經 LB 變成 0xffffffffffffff80 ，經 LBU 則是 0x80 。"
 ],
 [
  "book/03-isa.html#s5",
  "03  整數、分支與壓縮編碼",
  "壓縮指令與虛擬指令",
  "壓縮指令是真的兩個位元組。某些格式將 3 位暫存器欄位加 8，選用 x8–x15。 c.addi 展開成來源等於目的的加法。 c.j 使用 x0 作為 JAL 的目的。相對地， li 、 ret 、 mv 是組譯器寫法，可能展開成不同的指令。檢查 PC 時請看反組譯的實際長度。 FENCE 與 FENCE.I 在目前單 Hart、無指令快取的同步模型中前進 PC。這樣的測試無法證明多核心記憶體排序。"
 ],
 [
  "book/03-isa.html#s6",
  "03  整數、分支與壓縮編碼",
  "自我檢查",
  "從奇數地址 0x1003 執行 JALR，參數 rs1=0x1003、立即數為零，實際能跳到哪裡？ 展開解答 如果指令本身的 PC 就是奇數，會在取指前失敗。若只有 rs1 是 0x1003 而指令位於合法 PC，JALR 才會計算出目標 0x1002。"
 ],
 [
  "book/04-atomic.html#s1",
  "04  乘除、原子操作與保留狀態",
  "乘法為什麼有四種",
  "兩個 64 位數相乘，完整結果可以佔 128 位。MUL 留下低半部。MULH、MULHU、MULHSU 回傳高半部，分別使用有號乘有號、無號乘無號、有號乘無號。低半部相同並不意味高半部也相同。 把全一的暫存器乘以 2。若解讀為 −1，128 位乘積是 −2，高 64 位全一。若解讀為 2⁶⁴−1，高 64 位是 1。MULW 則只保留低 32 位再符號擴展。"
 ],
 [
  "book/04-atomic.html#s2",
  "04  乘除、原子操作與保留狀態",
  "在 Host 執行之前先判斷邊界",
  "輸入 DIV / DIVU 的結果 REM / REMU 的結果 除數非零且無溢位 有號商朝零截斷，無號依整數除法 被除數減去商乘除數 除數為 0 該寬度全一 原被除數 最小有號數除以 −1 原最小值 0 最後一列只適用有號運算。C++ 的有號除法在這兩個特殊情形不能直接求值。先分支處理，才能讓 Guest 在各種 Host 上得到相同結果。DIVW、DIVUW、REMW、REMUW 即使先做無號運算，最後仍要符號擴展 32 位結果。"
 ],
 [
  "book/04-atomic.html#s3",
  "04  乘除、原子操作與保留狀態",
  "LR / SC 的握手",
  "lr.w 讀取一個對齊的 word，符號擴展後寫進 rd，同時記住地址。 sc.w 嘗試寫回。當保留匹配且寫入成功時 rd=0。沒有匹配時 rd=1，不寫入。D 形式改用 8 bytes。下面是一個加一迴圈，a0 指向可寫且對齊的資料。 again: lr.w t0, (a0) addi t0, t0, 1 sc.w t1, t0, (a0) bnez t1, again src/cpu/executor.cpp L835–850 ↗ case Opcode::ScW: { if ((rs1_val & 3ULL) != 0) { return TrapInfo{ExceptionCode::StoreAmoAddressMisaligned, rs1_val}; } const bool reserved = hart.has_reservation(rs1_val); hart.clear_reservation(); if (reserved) { const auto err = memory.write_u32(rs1_val, static_cast<std::uint32_t>(rs2_val)); if (err != MemoryError::None) { return TrapInfo{map_store_error(err), rs1_val}; } hart.write_register(inst.rd, 0ULL); } else { hart.write_register(inst.rd, 1ULL); } 本版以地址記錄單一保留。SC 會消耗保留，Trap 與特權返回也會清除。它沒有建立多 Hart 一致性網路，不能用本實驗推論跨核心的競爭、DMA 失效或前進保證。"
 ],
 [
  "book/04-atomic.html#s4",
  "04  乘除、原子操作與保留狀態",
  "AMO 的兩個結果",
  "AMO 先讀舊值，再將操作結果寫回記憶體，最後把舊值交給 rd。假設 RAM 為 10、rs2 為 7， amoadd.w 完成後 RAM=17，rd=10。交換、加法、XOR、AND、OR、有號或無號的 MIN 與 MAX 都有 W/D 形式。W 形式回傳的舊值仍要符號擴展。 讀取階段也使用 Store 類型做權限判斷。缺少寫入權限的 AMO 應被歸到 Store/AMO fault。裝置端也能靠類型拒絕這種讀取，避免把 UART 接收佇列當作原子變數。"
 ],
 [
  "book/04-atomic.html#s5",
  "04  乘除、原子操作與保留狀態",
  "自我檢查",
  "SC 指令把 1 寫入 rd 和發生 Store Page Fault 有何不同？ 展開解答 前者是已完成的指令，軟體可分支重試。後者是例外，保存故障 PC，不能用 rd=1 取代錯誤回報。"
 ],
 [
  "book/05-csr.html#s1",
  "05  特權模式與 CSR",
  "同一顆 CPU 的三種身分",
  "M（Machine）負責平台韌體，S（Supervisor）負責作業系統核心，U（User）執行使用者程式。這是 Hart 當下的執行權限，分別編碼 3、1、0。切換權限不會替你把 31 個一般暫存器複製到別處。保存這些值的工作屬於 Guest 的 Trap 入口。 CSR 是控制與狀態暫存器。 csrr a0, sstatus 使用指令裡的 12 位地址選擇控制暫存器，不經 RAM 或匯流排。 csrr 是 csrrs a0,sstatus,x0 的組語別名。"
 ],
 [
  "book/05-csr.html#s2",
  "05  特權模式與 CSR",
  "CSR 的存取順序",
  "先用地址 bit 9:8 判斷最低權限。U 嘗試讀 0x300 （mstatus）會失敗。 檢查額外限制。S 模式存取 satp 時，TVM 可以阻擋。低權限讀計數器也要通過 counteren。 需要寫入時，bit 11:10 等於 3 代表唯讀。未實作的地址也不能任意讀成 0。 執行個別 CSR 的遮罩、別名與合法值規則。只有成功後才提交目的暫存器與下一個 PC。 src/cpu/csr.cpp L17–29 ↗ bool CsrFile::allowed(std::uint16_t a) const noexcept { if (a >= reg.size() || ((a >> 8) & 3u) > static_cast<unsigned>(mode)) return false; if (mode != Mode::Machine && a == csr_addr::kSatp && (reg[csr_addr::kMstatus] & status::tvm)) return false; if (a >= csr_addr::kCycle && a <= csr_addr::kInstret && mode != Mode::Machine) { const auto bit = 1u << (a - csr_addr::kCycle); return (reg[csr_addr::kMcounteren] & bit) && (mode != Mode::User || (reg[csr_addr::kScounteren] & bit)); } return true; } 操作 新值 避免讀或寫的條件 CSRRW、CSRRWI 直接替換 rd=x0 時略過讀，仍會寫 CSRRS、CSRRSI 舊值 OR 遮罩 rs1 欄位為 x0 或立即數為 0 時只讀 CSRRC、CSRRCI 舊值 AND 遮罩反相 條件同上 rs1 是 x5 且 x5 裡存零，仍然有寫入意圖。對唯讀 CSR 來說，這和編碼 rs1=x0 的結果不同。"
 ],
 [
  "book/05-csr.html#s3",
  "05  特權模式與 CSR",
  "常用暫存器對照",
  "S 地址 M 地址 關聯與用途 100 sstatus 300 mstatus S 只看到部分欄位。SIE=bit 1、SPIE=5、SPP=8、SUM=18、MXR=19 104 sie 304 mie 中斷局部使能，S 只看到 mideleg 委派的位元 144 sip 344 mip 中斷待處理。S 側僅允許寫已委派的 SSIP 105 stvec 305 mtvec Trap 入口基址與模式，bit 1 清零 140 sscratch 340 mscratch 軟體自用的暫存空間，常用來交換堆疊相關指標 141 sepc 341 mepc 返回 PC，最低位清零 142 scause、143 stval 342 mcause、343 mtval 原因碼與附加值 106 scounteren 306 mcounteren 僅保留低 3 位，依序控制 cycle、time、instret 180 satp 302 medeleg、303 mideleg 前者選頁表，後兩者分別委派例外和中斷，彼此不是別名 表中的地址均為十六進位。mstatus 還有 MIE、MPIE、MPP、MPRV，以及限制 S 操作的 TVM、TW、TSR。 misa 的擴充集合固定，寫入可成功但不改變。這是一種 WARL 行為，即允許軟體寫入候選值，但讀回的是實作支援的合法值。"
 ],
 [
  "book/05-csr.html#s4",
  "05  特權模式與 CSR",
  "三個容易混淆的計數",
  "0xc00 cycle 和 0xc02 instret 對應 mcycle 與 minstret。本版兩者皆在指令退休時增長，若當條指令已寫該計數器便略過自增。 0xc01 time 讀虛擬時鐘，連等待也會前進。U 要讀 time，mcounteren 與 scounteren 的 bit 1 都必須開啟。"
 ],
 [
  "book/05-csr.html#s5",
  "05  特權模式與 CSR",
  "自我檢查",
  "S 模式把 sie 寫成全一，mideleg 為 0x222 。哪些位元會透過 sie 讀到？ 展開解答 只有 bit 1、5、9，分別為軟體、計時器與外部的監督者中斷。是否真正進入 Trap 還取決於 pending、當前身分及全域開關。"
 ],
 [
  "book/06-trap.html#s1",
  "06  例外、中斷與返回",
  "兩條路匯入相同入口",
  "同步例外是目前指令造成的事件，例如非法編碼。非同步中斷由裝置或軟體設為待處理，Machine 在下一次取指前評估。以 64 位 cause 表示時，bit 63 是中斷標誌，剩下的位元表示事件編號。同步的 5 是讀取存取錯誤，中斷的 5 是監督者計時器，不能只印低位。 判斷事件 委派至 M 或 S 儲存 EPC、cause、tval 更新狀態並跳到向量 軟體處理後 xRET"
 ],
 [
  "book/06-trap.html#s2",
  "06  例外、中斷與返回",
  "選擇目標與入口",
  "M 執行中發生的事件不往下委派。其餘同步事件查 medeleg，非同步查 mideleg。中斷還要先滿足 mip & mie 。目標高於當前權限時可進入；目標與當前相同需對應的 xIE；目標低於當前則等待。本版從 MEI、MSI、MTI、SEI、SSI、STI 依序挑第一個合格者。 x 在 xepc、xstatus 等名稱代表所選權限。xTVEC 低兩位為模式，其餘為 BASE。Direct 向量一律進 BASE。Vectored 模式只對中斷使用 BASE + 4 × code ，同步例外仍進 BASE。這裡的 Direct 是向量模式，與 CLI 的 Direct Boot 獨立。 src/cpu/trap.cpp L24–44 ↗ void Hart::enter_trap(std::uint64_t cause, std::uint64_t value) { waiting = false; auto &c = csrs(); auto &s = c.reg[csr_addr::kMstatus]; const bool interrupt = cause >> 63; const auto code = cause & ~(1ULL << 63); const bool delegated = c.mode != Mode::Machine && code < 64 && ((c.reg[interrupt ? csr_addr::kMideleg : csr_addr::kMedeleg] >> code) & 1); c.reg[delegated ? csr_addr::kSepc : csr_addr::kMepc] = pc() & ~1ULL; c.reg[delegated ? csr_addr::kScause : csr_addr::kMcause] = cause; c.reg[delegated ? csr_addr::kStval : csr_addr::kMtval] = value; if (delegated) { s = (s & ~(status::spie | status::sie | status::spp)) | ((s & status::sie) << 4) | (c.mode == Mode::Supervisor ? status::spp : 0); c.mode = Mode::Supervisor; } else { s = (s & ~(status::mpie | status::mie | status::mpp)) | ((s & status::mie) << 4) | (static_cast<unsigned>(c.mode) << 11); c.mode = Mode::Machine; }"
 ],
 [
  "book/06-trap.html#s3",
  "06  例外、中斷與返回",
  "手算 U → S → U",
  "假設目前為 U，PC=0x400124，medeleg 已授權 bit 8，stvec=0x80201001，SIE 先前為 1。 時刻 狀態變化 原因 執行 ECALL sepc=0x400124，scause=8，stval=0 U 的環境呼叫是同步事件 入口 SPP=0，SPIE=1，SIE=0，PC=0x80201000 保存前一身分與開關，進 S 核心完成服務 Guest 將 sepc 改為 0x400128 ECALL 長 4 bytes，軟體選擇略過 SRET PC=0x400128，身分 U，SIE=1，SPIE=1，SPP=0 恢復先前狀態 如果是計時器中斷 5，向量入口會是 0x80201014 。若是缺頁，修補頁表後一般保留 sepc，讓原指令重試。盲目對任何例外都加 4，會漏掉尚未完成的操作，也會破壞壓縮指令的邊界。 MRET 使用 MPP、MPIE 與 mepc，只有 M 可執行。SRET 在 U 非法，S 中還受 TSR 限制。返回到低於 M 的身分時清 MPRV。這裡的返回只處理架構控制狀態，Guest 仍要恢復通用暫存器。"
 ],
 [
  "book/06-trap.html#s4",
  "06  例外、中斷與返回",
  "原因碼速查",
  "以下是中斷旗標為 1 時的編號，按本版仲裁順序排列。編號也對應 mip 與 mie 的位元位置。仲裁器認得一個編號，不代表平台一定有接上這條線。 編號 縮寫 來源與接線 11 MEI 機器外部中斷，本版 PLIC 僅連 S 3 MSI 機器軟體中斷，Firmware 的 CLINT msip 7 MTI 機器計時器，CLINT 的 mtime 與 mtimecmp 比較 9 SEI 監督者外部中斷，PLIC 匯集磁碟與 UART 1 SSI 監督者軟體中斷 5 STI 監督者計時器，Direct 計時器或韌體轉送 中斷旗標為 0 時改查下表。 事件 取指 讀取 寫入或 AMO 未對齊 0 4 6 Access Fault 1 5 7 Page Fault 12 13 15 另有非法指令 2、斷點 3、U/S/M ECALL 8/9/11。非法指令可從 tval 看編碼，地址類錯誤可看故障地址。Workbench 停在原指令，Firmware 模式則執行韌體或核心的入口程式。"
 ],
 [
  "book/06-trap.html#s5",
  "06  例外、中斷與返回",
  "自我檢查",
  "scause=0x8000000000000009 時，應先研究 S-mode ECALL 還是外部設備？ 展開解答 最高位是 1，所以是 supervisor external interrupt。沿著 PLIC 的 claim、裝置狀態、ACK 與 complete 檢查，不能只看編號 9。"
 ],
 [
  "book/07-bus.html#s1",
  "07  實體匯流排、RAM 與 ROM",
  "一筆要求需要四種資訊",
  "一筆交易包含目標地址、類型、寬度，以及寫入時的值。MemoryInterface 提供 u8、u16、u32、u64 的讀寫方法。Fetch 與 Load 都是讀，但裝置可以只接受普通資料讀取。AMO 的讀取部分用 Store 類型檢查。傳回的 MemoryError 由 CPU 按原事件轉成例外。 PhysicalBus 使用區域表。每個區域存 base、size 和端點參照。登記時拒絕零長度、位址回繞與重疊。令 A 是交易起點，W 是寬度。先比較 A >= base 、 W <= size ，再檢查 A - base <= size - W 。這種寫法避免先計算 A+W 造成 64 位溢位。 src/memory/physical_bus.cpp L24–33 ↗ const PhysicalBus::Region* PhysicalBus::find_region(std::uint64_t addr, std::uint64_t width) const noexcept { for (const auto& region : regions_) { if (addr >= region.base && width <= region.size && addr - region.base <= region.size - width) { return &region; } } return nullptr; } template<class T>"
 ],
 [
  "book/07-bus.html#s2",
  "07  實體匯流排、RAM 與 ROM",
  "本版地址表",
  "以下用半開區間表示。右端是第一個不在區域內的地址。裝置窗口的大小只限制路由，窗口內還有暫存器級別的規則。 起點 排他終點 端點 適用模式 0x00001000 0x00002000 Reset ROM，4 KiB Firmware 0x02000000 0x02010000 CLINT Firmware 0x0c000000 0x0c400000 PLIC 兩種系統模式 0x10000000 0x10000100 UART，byte 存取 全部 0x10001000 0x10002000 VirtIO Block，第 0 槽 掛載磁碟時 0x10002000 0x10009000 其他七個空傳輸槽 Firmware 0x20000000 0x22000000 32 MiB 唯讀 Flash Firmware 0x80000000 0x80100000 1 MiB RAM Bare、Workbench 0x80000000 0x88000000 128 MiB RAM Direct、Firmware 0x80200000 是 RAM 中的核心入口， 0x87e00000 是裝置樹的位置，兩者都沒有獨立裝置。"
 ],
 [
  "book/07-bus.html#s3",
  "07  實體匯流排、RAM 與 ROM",
  "位元組如何組回數值",
  "從 0x80000008 寫入 32 位 0x12345678 ，Bus 把地址換成 RAM 偏移 8。RAM 依序存 78 56 34 12 。同一地址讀 u16 得 0x5678 。若改從偏移 9 讀 u16，即使兩個 byte 都存在，仍因自然對齊而失敗。 RAM 允許取指與資料存取。Rom 只讀，並拒絕 Store 類型的讀取。Flash 使用同一個 Rom 實作，沒有擦除、寫入、磨損或斷電時序模型。"
 ],
 [
  "book/07-bus.html#s4",
  "07  實體匯流排、RAM 與 ROM",
  "端點與除錯器",
  "MMIO 是用記憶體位址操作裝置。UART 的偏移 0 可以取出下一個接收字元，所以除錯器若用普通 load 掃描整張位址圖，可能改變 Guest 的輸入。 Machine::read_ram 只讀 RAM。磁碟 DMA 也只接受 RAM 範圍，但可依描述符寫入。"
 ],
 [
  "book/07-bus.html#s5",
  "07  實體匯流排、RAM 與 ROM",
  "自我檢查",
  "在裸機模式從 0x800ffffc 讀 8 bytes，會自動先讀 4 bytes 再讀下一個端點嗎？ 展開解答 不會。直接交給 Bus 時，完整要求跨出 1 MiB 邊界，得到 AccessFault。若從 CPU 經 MMU 發出，同一地址又不符合 8-byte 對齊，MMU 先報 Misaligned。判斷錯誤要標明觀察層。"
 ],
 [
  "book/08-sv39.html#s1",
  "08  Sv39 三層頁表與缺頁",
  "兩種地址，兩層權限",
  "VA 是程式使用的虛擬地址，PA 是匯流排上的實體地址。兩個行程都可能使用 0x400000 ，卻因 satp 指向不同的根頁表而取得不同實體頁。MMU 回答如何翻譯和允許何種操作。下一章的 PMP 再檢查實體存取權限。 satp 的 bit 63:60 是 MODE。0 為 Bare，8 為 Sv39。59:44 是 ASID，43:0 是根頁表實體頁號 PPN。本版沒有 TLB，ASID 不參與快取選擇。有效身分為 M 時不做 Sv39 翻譯；若 MPRV=1，M 的資料存取改用 MPP，取指仍用 M。"
 ],
 [
  "book/08-sv39.html#s2",
  "08  Sv39 三層頁表與缺頁",
  "拆解虛擬地址",
  "一張頁表大小為 4096 bytes，每項 8 bytes，所以可容納 512 項，剛好需要 9 位索引。三層共 27 位，加上頁內 12 位得到 39 位。bit 63:39 必須全部等於 bit 38，否則是非正規地址。"
 ],
 [
  "book/08-sv39.html#s3",
  "08  Sv39 三層頁表與缺頁",
  "完整算例",
  "假設 satp=0x8000000000081000 ，根表位於 0x81000000 。VA 選 0x0000000040203120 ，三個索引依序為 1、1、3，頁內位移 0x120。假設頁表內容如下。 層 PTE 的實體地址 條目解讀 L2 0x81000000 + 1 × 8 = 0x81000008 V=1，下一張表在 0x81001000 L1 0x81001000 + 1 × 8 = 0x81001008 V=1，下一張表在 0x81002000 L0 0x81002000 + 3 × 8 = 0x81002018 PPN=0x82000，V/R/W/U=1 L0 條目的初值為 (0x82000 << 10) | 0x17 = 0x20800017 。U 讀取會把 A 位置一，條目變成 0x20800057 。之後 U 寫入設 D，變成 0x208000d7 。最終資料地址為 0x82000120 。一次資料讀取可能先需要三次頁表讀取與一次 A 位更新。"
 ],
 [
  "book/08-sv39.html#s4",
  "08  Sv39 三層頁表與缺頁",
  "如何判斷葉節點",
  "位元 名稱 本版檢查 0 V 0 即缺頁。W=1 且 R=0 同樣無效 1、2、3 R、W、X R 或 X 代表葉。非葉不可帶 U、A、D 4 U U 模式必須為 1。S 讀寫 U 頁須 SUM，S 永遠不可從 U 頁取指 5 G 全域標誌。無 TLB，不改變本次翻譯 6、7 A、D 存取時設 A，寫入時再設 D 9:8 RSW 軟體保留 53:10 PPN 下一張表或目標頁的實體頁號 63:54 高位 本版不支援其他 PTE 擴充，非零則缺頁 當 MXR=1，資料讀也接受 X-only 葉。L2、L1、L0 葉分別映射 1 GiB、2 MiB、4 KiB。實體基址必須對齊頁面大小。例如 L1 葉的 PPN 最低 9 位必須為零。缺少下一層而 L0 仍非葉時也要失敗。 src/memory/mmu.cpp L45–56 ↗ const auto required = fetch ? X : store ? W : ((s & status::mxr) ? R | X : R); if (!(pte & required)) return page; // Single hart, synchronous bus: no interleaving during the PTE update. const auto updated = pte | A | (store ? D : 0); if (updated != pte && (!c_.pmp.permits(slot, 8, AccessType::Store, false) || bus_.write_u64(slot, updated) != MemoryError::None)) return access; const auto pa = table | (va & mask); return c_.pmp.permits(pa, width, type, false) ? Result::success(pa) : access; } return page;"
 ],
 [
  "book/08-sv39.html#s5",
  "08  Sv39 三層頁表與缺頁",
  "缺頁如何恢復",
  "對應頁不存在，CPU 保存故障 PC、原因與地址。Guest 決定要配置、換入、修正權限或結束行程。若決定重試，核心更新 PTE 並執行必要的 sfence.vma ，再用 SRET 回到原指令。本版每次重新走訪，沒有要清除的快取；仍檢查 U 權限和 S 模式 TVM。"
 ],
 [
  "book/08-sv39.html#s6",
  "08  Sv39 三層頁表與缺頁",
  "自我檢查",
  "若頁表本身落在禁止讀取的實體範圍，應回報「PTE 無效」嗎？ 展開解答 不能。此時根本沒能讀到 PTE，會回報原操作對應的 Access Fault。若成功讀到條目但 V=0，才是 Page Fault。"
 ],
 [
  "book/09-pmp.html#s1",
  "09  PMP 與實體記憶體保護",
  "為什麼有頁表還需要 PMP",
  "S 模式可以管理頁表。若它把某個 VA 指到 OpenSBI 的程式區，單靠 S 自己設定的頁表不能保證韌體仍受保護。Physical Memory Protection 由 M 模式配置，對實體存取再做一次檢查。此平台只在 Firmware 模式啟用這組硬體。 這版有 16 個條目、4-byte 粒度與 56 位實體地址。 pmpcfg0 （0x3a0）和 pmpcfg2 （0x3a2）各存八個設定 byte。 pmpaddr0..15 （0x3b0–0x3bf）各保留 54 位。地址欄位一般以 4 bytes 為單位。"
 ],
 [
  "book/09-pmp.html#s2",
  "09  PMP 與實體記憶體保護",
  "一個設定 byte 的讀法",
  "最下面三位是 R/W/X，bit 4:3 選地址匹配模式，bit 7 是 L 鎖定。bit 6:5 清零。實作遇到 W=1、R=0 時清除 W。 A 模式 範圍規則 00 OFF 不參與匹配 01 TOR 前一地址左移 2 當下界，本項左移 2 當排他上界。第一項的下界為零 10 NA4 本項左移 2，覆蓋 4 bytes 11 NAPOT 由末端連續 1 個數 k 得長度 2^(k+3)，清除基址低位 例如 pmpaddr=9（二進位 1001），末端恰有一個 1。NAPOT 長度為 16 bytes。9×4=36，向下對齊 16 得到 32，所以覆蓋 [32,48)。若地址從 44 開始、寬 8，就不能由這一項完整涵蓋。"
 ],
 [
  "book/09-pmp.html#s3",
  "09  PMP 與實體記憶體保護",
  "判斷順序與鎖定",
  "從條目 0 起往後找，第一個與交易任何位元組相交的條目取得決定權。即使後面還有較寬鬆的規則，也不能用它補足跨界的部分。整個交易被包含後，M 遇未鎖定條目可略過 R/W/X 檢查。鎖定條目連 M 都要遵守。完全沒有匹配時，啟用中的 PMP 對 S/U 拒絕，對 M 放行。 src/cpu/pmp.cpp L39–61 ↗ bool Pmp::permits(std::uint64_t a, unsigned width, AccessType type, bool machine) const { if (!enabled) return true; if (!width || a >= (1ULL << 56) || width > (1ULL << 56) - a) return false; const unsigned permission = type == AccessType::Fetch ? 4 : type == AccessType::Load ? 1 : 2; for (unsigned i = 0; i < 16; ++i) { const auto c = config_[i]; if (!(c & mode)) continue; auto lo = address_[i] << 2, hi = lo + 4; if ((c & mode) == tor) { hi = lo; lo = i ? address_[i - 1] << 2 : 0; } if ((c & mode) == napot) { const auto size = 1ULL << (3 + std::countr_one(address_[i])); lo &= ~(size - 1); hi = lo + size; } if (lo >= hi || a >= hi || a + width <= lo) continue; return a >= lo && a + width <= hi && ((machine && !(c & lock)) || (c & permission)); 鎖定會阻止改寫本項配置和地址。若鎖住的是 TOR 條目，前一項的地址也被保護，否則只改下界就能改變已鎖範圍。Machine 重置後保留硬體的存在，但配置需由 OpenSBI 重新建立。"
 ],
 [
  "book/09-pmp.html#s4",
  "09  PMP 與實體記憶體保護",
  "和 Sv39 的交會",
  "頁表走訪對 PTE 的讀取和 A/D 寫回使用 S 等級檢查。即使葉頁允許寫入，若 PMP 不允許更新頁表，仍可能得到 Access Fault。裸地址路徑也會呼叫 PMP。VirtIO 的 DMA 則經 RAM 範圍檢查，不會經過 Hart 的 PMP 或 Sv39，平台沒有 IOMMU。"
 ],
 [
  "book/09-pmp.html#s5",
  "09  PMP 與實體記憶體保護",
  "自我檢查",
  "M 模式設 MPRV=1、MPP=S，執行 LD 讀取未匹配的實體頁。是否仍享有 M 的預設放行？ 展開解答 資料存取改採 S 的有效身分，因此預設拒絕。M 的取指不受這個 MPRV 設定影響。"
 ],
 [
  "book/10-uart.html#s1",
  "10  UART 與終端機",
  "先讓兩端說同一種語言",
  "UART 是序列埠。WUWACP 模擬其軟體可見的暫存器行為。Guest 操作 0x10000000 起的位址，Host 端只有接收佇列和輸出回呼。資料以 byte 傳遞，文字編碼和換行規則由兩端軟體決定。 Host 輸入 0x41 RX FIFO Guest LBU Guest SB TX sink 終端 A"
 ],
 [
  "book/10-uart.html#s2",
  "10  UART 與終端機",
  "暫存器速查",
  "以下偏移都從 UART base 起算。端點只接受 byte 資料讀寫，指令取指或 16、32、64 位要求會失敗。DLAB 是 LCR 的 bit 7，決定前兩個地址的意義。 偏移 讀取 寫入與副作用 0 RBR 取走一個 byte，空時回 0 THR 立即呼叫 sink 輸出 1 IER 接收中斷使能 只保留 bit 0 0、1，DLAB=1 除頻值低、高 byte 只更新除頻暫存，不輸出字元 2 IIR，有 RX 中斷回 4，否則回 1 FCR bit 1 會清空 RX 3、4 LCR、MCR 保存線路與數據機控制值 5 LSR 狀態，有資料 0x61，無資料 0x60 未提供寫入 6、7 MSR 固定零、SCR 暫存 僅 SCR 可讀寫 LSR 的 bit 5、6 永遠設置，代表本模型沒有傳送排隊時間。bit 0 才是 RX 有資料。不能用資料暫存器回傳零判空，真正的 NUL 字元也是零。讀 LSR 不會動到 FIFO。"
 ],
 [
  "book/10-uart.html#s3",
  "10  UART 與終端機",
  "一段會回送的程式",
  "lui t0, 0x10000 poll: lbu t1, 5(t0) andi t1, t1, 1 beqz t1, poll lbu t2, 0(t0) sb t2, 0(t0) ebreak 先算 0x10000 << 12 ，得到 UART 地址。若已注入字元 A，第一次 LBU 得 0x61，ANDI 後為 1，所以不跳。第二次 LBU 取到 0x41，FIFO 長度減一。最後的 SB 經相同偏移輸出 0x41。若 DLAB 還開著，同一段程式讀寫的是除頻值。 src/devices/uart.cpp L83–93 ↗ bool Uart::enqueue_rx(std::span<const std::uint8_t> bytes) noexcept { if (bytes.size() > receive_capacity - rx_size_) return false; for (const auto byte : bytes) { const auto tail = (rx_head_ + rx_size_) % receive_capacity; receive_[tail] = byte; ++rx_size_; } return true; }"
 ],
 [
  "book/10-uart.html#s4",
  "10  UART 與終端機",
  "Host 如何交付資料",
  "接收容量為 16 bytes。 enqueue_rx 先確認整批都放得下，否則原狀退回。環形佇列的尾端索引為 (head + size) % capacity 。剩兩格時送三個字元不會偷偷吃掉前兩個。系統 CLI 會拆批，Workbench 則讓你等 Guest 先讀。 當 IER bit 0 開啟而 FIFO 非空，UART 拉高 IRQ 10。若 Guest 只看狀態而不讀 RBR，完成中斷後仍可能再收到通知。UART 的佇列與 PLIC 的 pending 是兩份分開的狀態。"
 ],
 [
  "book/10-uart.html#s5",
  "10  UART 與終端機",
  "自我檢查",
  "用 lw 讀 UART 偏移 0，能一次取得四個字元嗎？ 展開解答 不行。Bus 保留原寬度，UART 拒絕這次交易，FIFO 保持不變。要逐次讀 byte，並先看 LSR。"
 ],
 [
  "book/11-clock.html#s1",
  "11  虛擬時間、CLINT 與 WFI",
  "三個不同的時鐘問題",
  "「電腦過了多久」、「CPU 做完多少指令」和「模擬器跑了幾秒」分別對應 Guest time、retired 和 Host 單調時鐘。本平台約定每個執行槽位前進一個 tick。定義時間基準 10,000,000 Hz，所以每 tick 表示 100 ns 的 Guest 時間。這是功能模型的計時規則，沒有模擬管線停頓或真的每 100 ns 喚醒 Host。 假設讀到 time=1,200,000 ，想在 50 ms 後收到事件。需要 500,000 ticks，所以傳給 SBI TIME 的絕對期限是 1,700,000。若錯把 500,000 直接寫入比較值，期限早已過去。"
 ],
 [
  "book/11-clock.html#s2",
  "11  虛擬時間、CLINT 與 WFI",
  "相同服務，兩種實作",
  "項目 Direct Firmware 時間來源 Timer::tick Clint::tick，同步 CSR time S 的 ECALL Direct SBI 記錄 deadline 交由 Guest OpenSBI 在 M 處理 比較成立 設定 STIP 硬體設 MTIP，OpenSBI 處理並通知 S 下一個期限 更新虛擬 deadline 韌體寫 mtimecmp mtime ≥ mtimecmp MTIP 待處理 M-mode Trap OpenSBI 處理 STIP 待處理 S-mode 排程器"
 ],
 [
  "book/11-clock.html#s3",
  "11  虛擬時間、CLINT 與 WFI",
  "CLINT 的三個暫存器",
  "基址 0x02000000 。它是 Hart 本地的中斷來源，不走 PLIC。單 Hart 版本只有一份比較值及軟體旗標。 偏移 欄位 作用 0x0000 msip，32 位 bit 0 控制 mip.MSIP，機器軟體中斷碼 3 0x4000 mtimecmp，64 位 無號比較門檻。重置值為全一 0xbff8 mtime，64 位 每槽加一，重置為零 可用完整 64 位操作兩個時間暫存器，也可用低、高 32 位分別讀寫。分兩次寫入會短暫形成新舊各半的數值。若需用兩次以上的窄寫更新比較值，可以先把低半寫成全一，更新高半後再寫最終低半，減少中途誤觸發。 src/devices/clint.cpp L6–12 ↗ void Clint::tick(CsrFile &c) { c.time = ++time; auto &mip = c.reg[csr_addr::kMip]; mip = (mip & ~std::uint64_t(msip | mtip)) | (time >= compare ? mtip : 0) | (software ? msip : 0); } std::uint32_t Clint::read(std::uint32_t a) { if (a == 0)"
 ],
 [
  "book/11-clock.html#s4",
  "11  虛擬時間、CLINT 與 WFI",
  "WFI 何時繼續",
  "WFI 成功執行後，PC 已前進，Hart 進入 waiting。系統模式繼續更新時鐘。局部使能的來源 pending 時可離開等待；是否真的跳入向量還要通過委派與全域中斷規則。U 執行 WFI，或 S 在 TW 設置時執行，本版回報非法指令。 這解釋了為何 WUWAOS 的閒置迴圈可能有大量 timer_wakes ，而 timer_irqs 為零。它可以在全域關閉時醒來，自己檢查期限並取消計時。驗證搶占需讓 U 程式一直運算，直到它真的被中斷並重新排程。"
 ],
 [
  "book/11-clock.html#s5",
  "11  虛擬時間、CLINT 與 WFI",
  "自我檢查",
  "machine_timer_irqs=236 而 timer_irqs=6 ，能推論另外 230 次中斷遺失嗎？ 展開解答 不能。前者統計 M 計時器 Trap，後者統計 S 計時器 Trap。閒置喚醒、韌體轉送與 Guest 重新設定期限使兩者不必一對一。還要比對排程器的 time slice expired 紀錄。"
 ],
 [
  "book/12-plic.html#s1",
  "12  PLIC 外部中斷仲裁",
  "中斷號有兩個層次",
  "磁碟是來源 1，UART 是來源 10。兩者都進入 PLIC（平台層級中斷控制器）。PLIC 向 Hart 送出的是 SEIP，CPU 進入 S 外部中斷時 scause 低位是 9。核心需再讀 claim 才知道來源編號。看到 9 不代表裝置 9 發出了中斷。 本版只有一個 supervisor context。context 是一組獨立的使能和門檻設定。裝置樹用 interrupts-extended = <1 9> 表示 phandle 1 的 CPU 中斷控制器接受第 9 類通知。"
 ],
 [
  "book/12-plic.html#s2",
  "12  PLIC 外部中斷仲裁",
  "依位址操作仲裁器",
  "基址 0x0c000000 ，以下偏移均用對齊的 32 位資料操作。ID 0 表示沒有可領取的來源。 偏移 名稱 語意 4 × id Priority ID 1–31，值 0–7，0 表示停用優先序 0x1000 Pending 每個 bit 對應一個尚未領取的 ID 0x2000 Enable 允許此 context 看到哪些 ID，bit 0 忽略 0x200000 Threshold 最高優先序必須嚴格大於此值才送通知 0x200004 Claim / Complete 讀取領取一項，寫回 ID 完成處理"
 ],
 [
  "book/12-plic.html#s3",
  "12  PLIC 外部中斷仲裁",
  "同時有兩台裝置要求服務",
  "假設 Enable=0x402，即 bit 1 和 bit 10。兩條線都拉高，兩者優先序相同且非零，先挑 ID 較小的磁碟。若把 UART 調高，則由 UART 先被領取。改變下方門檻，觀察通知與 claim 的差異。 src/devices/plic.cpp L17–28 ↗ unsigned Plic::select() const { unsigned best = 0; for (auto bits = pending_ & enabled_; bits; bits &= bits - 1) { const auto id = std::countr_zero(bits); if (priority_[id] > priority_[best]) best = id; } return best; } bool Plic::asserted() const { return priority_[select()] > threshold_; } std::uint32_t Plic::read(std::uint32_t a) { if (a < 128)"
 ],
 [
  "book/12-plic.html#s4",
  "12  PLIC 外部中斷仲裁",
  "一次完整中斷的時序",
  "裝置拉高來源線。PLIC 記錄 pending。來源線降回低電位不會自行取消已鎖存的要求。 從 pending 且 enabled 的集合選出最高非零優先序。超過門檻時，Machine 將 SEIP 放入 mip。 Hart 依委派、sie 與身分決定是否進入 Trap。讀 claim 時，PLIC 清該 pending 並記住已領取。 驅動操作來源裝置。例如從 UART 排空接收資料，或寫 VirtIO INTERRUPT_ACK。 把 ID 寫回 complete。若來源仍高，要求可以再次進入 pending。 若缺少第 4 步，可能一直重進中斷。若缺少第 5 步，同一來源可能無法再次被領取。兩個錯誤的症狀相反。診斷時先核對 Guest 的 claims、handled、spurious，再看裝置是否還有未清事件。"
 ],
 [
  "book/12-plic.html#s5",
  "12  PLIC 外部中斷仲裁",
  "自我檢查",
  "最高優先序與 threshold 都為 2。此時輪詢 claim 能得到 ID 嗎？ 展開解答 可以。門檻控制通知，claim 不受其限制。仍須有啟用且優先序大於零的待處理來源。這是輪詢 claim 與等待外部 Trap 的重要差別。"
 ],
 [
  "book/13-virtio.html#s1",
  "13  VirtIO MMIO 與裝置協商",
  "裝置與傳輸協定分工",
  "VirtIO 定義驅動和虛擬裝置溝通的規則。這裡用 MMIO 暫存器做識別、配置與通知，用 Guest RAM 的 split virtqueue 傳送大量資料。Block 裝置解讀磁區。WUFS 的檔案名稱、目錄與日誌仍由 Guest 自己解讀。 實機型態可不同。本平台使用現代 MMIO version 2、單一 split queue、最多 128 個直接描述符。第 0 槽基址 0x10001000 ，每槽間距 0x1000。Firmware 還映射七個空槽。它們回傳識別字和版本，但裝置 ID 是零。這讓 Flash Loader 能掃過所有槽位。"
 ],
 [
  "book/13-virtio.html#s2",
  "13  VirtIO MMIO 與裝置協商",
  "暫存器契約",
  "全部是相對槽位的 32 位偏移。欄位中的高低兩半各自佔一個 word。 偏移 欄位 本版內容或行為 0x000、004、008、00c Magic、Version、DeviceID、VendorID 0x74726976、2、2、0x41575557 0x010、014 DeviceFeatures、Sel 選 0 讀 bit 9 FLUSH，選 1 讀 bit 0 VERSION_1 0x020、024 DriverFeatures、Sel 寫回同意採用的各半功能 0x030、034、038 QueueSel、NumMax、Num 選第 0 個佇列，讀上限，寫實際長度 N 0x044、050 QueueReady、QueueNotify 宣告配置完成，寫佇列編號 0 通知 0x060、064 InterruptStatus、InterruptACK 讀原因，對應位寫 1 清除 0x070 Status 握手狀態，寫零重置 0x080、084 QueueDesc 描述符表的實體地址 0x090、094 QueueDriver 可用環的實體地址 0x0a0、0a4 QueueDevice 完成環的實體地址 0x100、104 Capacity 低、高半合成磁區數，每區 512 bytes"
 ],
 [
  "book/13-virtio.html#s3",
  "13  VirtIO MMIO 與裝置協商",
  "逐步完成握手",
  "0 重置 1 ACKNOWLEDGE 3 DRIVER 11 FEATURES_OK 設定佇列 15 DRIVER_OK 這張圖的狀態值都是十進位。驅動通常先寫 0 並等讀回 0，接著累加 ACKNOWLEDGE 與 DRIVER。讀裝置功能後，驅動在高半寫 1 表示 VERSION_1，在低半可寫 0x200 接受 FLUSH。設定 FEATURES_OK 後要讀回確認。本版不接受未知低半位元或缺少高半的版本位。 以 N=8 為例，設定 QueueNum、三個地址的低高半，最後 QueueReady=1。N 必須非零、是 2 的次方且不超過上限。地址對齊與範圍會在 notify 時檢查。驅動最後加入 DRIVER_OK。若佇列已 ready，本版不再接受任意覆寫其大小或地址。 src/devices/virtio_block.cpp L100–104 ↗ q_.status |= v & 0x8f; if (q_.high != 1 || (q_.low & ~flush_feature) || (q_.status & 3) != 3) q_.status &= ~features_ok; if (!(q_.status & features_ok)) q_.status &= ~driver_ok;"
 ],
 [
  "book/13-virtio.html#s4",
  "13  VirtIO MMIO 與裝置協商",
  "為何要重置兩次",
  "開機期間 Flash Loader 與核心會先後接手同一顆磁碟。前者在自己的工作 RAM 建描述符。核心若沿用舊 descriptor address，就可能將結果寫入已改作他用的 RAM。重置可清除游標、功能選擇、IRQ 和共享地址，磁碟檔案內容不會跟著歸零。 本端點只是 VirtIO 1.2 的一部分。未協商 packed ring、indirect descriptors 或多佇列。寄存器 handshake 成功並不表示任意驅動送來的描述符排列都能被處理。"
 ],
 [
  "book/13-virtio.html#s5",
  "13  VirtIO MMIO 與裝置協商",
  "自我檢查",
  "讀到 Magic 和 Version 都正確，是否已找到唯一的磁碟？ 展開解答 還要讀 DeviceID。空槽回 0，Block 為 2。這一版 WUWAOS Flash Loader 要掃描八槽並確認只有一顆符合條件的裝置。"
 ],
 [
  "book/14-dma.html#s1",
  "14  Virtqueue、DMA 與磁碟完成",
  "三塊共享記憶體",
  "驅動和裝置交換的是 Guest 實體地址。裝置先確認地址不低於 RAM base，減去基址後再以剩餘空間驗證長度。整個區間通過檢查，才取得限長的 byte span。這是 Guest DMA 與 Host 檔案系統之間的邊界。 結構 對齊 本版存取的最小長度 N=8 Descriptor table 16 16N 128 bytes Available ring 2 4 + 2N 20 bytes Used ring 4 4 + 8N 68 bytes 每個描述符依序有 64 位地址、32 位長度、16 位 flags 和 16 位 next。bit 0 NEXT 表示繼續走，bit 1 WRITE 表示 裝置有權寫入 。讀磁碟時資料緩衝區必須允許裝置寫入，方向要站在裝置這邊判斷。"
 ],
 [
  "book/14-dma.html#s2",
  "14  Virtqueue、DMA 與磁碟完成",
  "一次成功讀取",
  "假設描述符表在 0x81000000 ，可用環在 0x81000100 ，完成環在 0x81000200 。三者互不重疊。設定以下三項，其餘暫時不用。 索引 地址 長度 flags next 作用 0 0x81000400 16 1 1 type=0、reserved=0、sector=7 1 0x81000800 512 3 2 裝置填入資料 2 0x81000c00 1 2 忽略 裝置填入狀態 驅動把 head=0 放到 available 的 ring[0]，將 idx 由 0 推進到 1，再寫 QueueNotify=0。裝置從描述符 0 走到 2，驗證方向與範圍後，將 Host 檔案位置設成 7 × 512 = 3584 。讀入 512 bytes、寫一個成功狀態 byte。used[0].id 為 0，len 為 513 ，used.idx 變成 1。 Driver 發佈 head Notify 驗證鏈與 DMA 磁區 I/O 寫 used 與狀態 通知 PLIC"
 ],
 [
  "book/14-dma.html#s3",
  "14  Virtqueue、DMA 與磁碟完成",
  "環為什麼要有兩種索引",
  "cursor 是裝置已消費數量，available.idx 是驅動已發布數量。兩者皆為 16 位。若 cursor=65535 而 idx=1，按 16 位減法還有兩筆。對 N=8 來說，下一個槽位依序是 7、0。若差值大於 N，驅動已經越過可供驗證的範圍。 src/devices/virtio_block.cpp L134–156 ↗ bool VirtioBlock::notify() { const auto n = q_.num; if (q_.desc % 16 || q_.avail % 2 || q_.used % 4) return false; auto table = dma(q_.desc, 16 * n), available = dma(q_.avail, 4 + 2 * n), used = dma(q_.used, 4 + 8 * n); if (table.empty() || available.empty() || used.empty()) return false; const auto end = static_cast<std::uint16_t>(get(available, 2, 2)); if (static_cast<std::uint16_t>(end - q_.cursor) > n) return false; while (q_.cursor != end) { const auto slot = q_.cursor % n; const auto head = static_cast<unsigned>(get(available, 4 + 2 * slot, 2)); const auto length = request(table, head); if (!length) return false; put(used, 4 + 8 * slot, 4, head); put(used, 8 + 8 * slot, 4, length); ++q_.cursor; put(used, 2, 2, q_.cursor); if (!(get(available, 0, 2) & 1)) q_.irq |= 1; 本版在 notify 呼叫內同步完成處理。完成後若 available.flags 的低位沒有要求抑制通知，IRQ bit 0 置位。Guest 讀取 used 與狀態後清裝置中斷，再完成 PLIC 的來源。"
 ],
 [
  "book/14-dma.html#s4",
  "14  Virtqueue、DMA 與磁碟完成",
  "寫入、同步與失敗語意",
  "OUT，type 1 。裝置讀取 Guest 資料，寫磁碟。成功時只寫狀態 byte，所以完成長度為 1。 FLUSH，type 4 。需先協商功能，只有 header 與 status。執行 fflush，再依平台呼叫 _commit 或 fsync。這只表示 Host 同步呼叫的結果，沒有做實體拔電測試。 請求錯誤 。狀態 0 成功、1 I/O 錯誤、2 不支援。總資料長度須非零、整除 512、不超過 128 MiB，並在容量內。 結構錯誤 。無效地址、循環或越界的鏈、方向不符等可能無法安全回填狀態。裝置設 NEEDS_RESET 和設定變更中斷，不能假裝完成。走訪次數上限是 N。"
 ],
 [
  "book/14-dma.html#s5",
  "14  Virtqueue、DMA 與磁碟完成",
  "自我檢查",
  "磁碟大小 16 MiB。從 sector 32767 讀取 1024 bytes，結果如何？ 展開解答 總共 32768 個磁區，從最後一個磁區起僅剩一個。兩磁區請求會回 I/O 錯誤。檢查使用「要求數量大於容量減起點」，避免直接相加而溢位。"
 ],
 [
  "book/15-elf.html#s1",
  "15  從 ELF 到第一個字元",
  "先做一個可重現的實驗",
  "在 WUWACP 根目錄使用 C++20 編譯器、CMake 和 Ninja。以下使用 Linux 命令，Windows 可在執行檔名稱後加 .exe 。先把標準輸出和診斷分流。 cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release cmake --build build/release --target wuwacp ./build/release/wuwacp tests/fixtures/hello.elf 2>build/hello.log readelf -h -l tests/fixtures/hello.elf 預期終端顯示 Hello World! ，後面有一個 LF。診斷的關鍵數字是 retired=74 和 pc=0x8000002e 。最後一條 ebreak 使 Bare 模式回報 Breakpoint，並停在該指令的位置。這個測試沒有啟動作業系統。"
 ],
 [
  "book/15-elf.html#s2",
  "15  從 ELF 到第一個字元",
  "Loader 的信任邊界",
  "ELF 的 section 用來組織連結資訊。載入時要找的是 Program Header 描述的 segment。CLI 限制 ELF 檔案大小，載入器逐欄讀取小端序數字。先確認 64 bytes 檔頭、ELF64、RISC-V、靜態 ET_EXEC 以及每筆 56 bytes 的表格範圍。遇到 PT_INTERP 或 PT_DYNAMIC 就拒絕，因為本平台不提供動態連結器。 檢查檔頭 走訪 PT_LOAD 檢查區間與入口 建立 RAM 映像 reset 至 e_entry 欄位 約束 防止的問題 p_offset、p_filesz 檔案能完整提供來源 bytes 截斷檔案讀越界 p_memsz 至少涵蓋 p_filesz 複製超過目的段 p_align 0、1 或 2 的冪，後者要求檔案偏移和地址同餘 段在頁內位置錯誤 p_paddr、p_vaddr 非空段兩者相同，依地址遞增且不重疊，位於可載入 RAM 重設時覆寫另一段或 DTB e_entry 偶數且位於可執行段，檔案至少提供兩個入口 bytes 從 BSS 或資料段取第一條指令 src/elf_loader.cpp L70–84 ↗ if (filesz > memsz || !fits(offset, filesz, file.size())) { throw std::invalid_argument(\"Invalid PT_LOAD file range\"); } if (align > 1 && (!std::has_single_bit(align) || offset % align != address % align)) { throw std::invalid_argument(\"Invalid PT_LOAD alignment\"); } if (memsz == 0) continue; if (physical != address || address < Machine::ram_base || !fits(address - Machine::ram_base, memsz, image.ram.size())) { throw std::invalid_argument(\"PT_LOAD requires identity-mapped RAM\"); } // The gABI orders PT_LOAD by virtual address. Disallow shared bytes. if (address < previous_end) { throw std::invalid_argument(\"Overlapping or unordered PT_LOAD segments\"); } 這些檢查保證載入範圍。入口處若是需要四個 bytes 的指令，後半的取指結果仍由 Hart 決定。段的 PF_X 用於驗證入口，平坦 RAM 沒有自動轉成按段保護的頁表。"
 ],
 [
  "book/15-elf.html#s3",
  "15  從 ELF 到第一個字元",
  "用真實配置核算",
  "hello.elf 的第一段從檔案 0x100 複製 50 bytes 到 0x80000000 。最前面故意放了兩個 bytes 的 unimp 。真正入口是 0x80000002 。這讓忽略 e_entry 的實作一開始就出錯。 第二段從 0x200 複製 14 bytes 到 0x80001000 ，記憶體大小為 24。差額 10 包含兩個對齊 bytes 和八個 scratch bytes。先建全零映像、再複製有檔案內容的區段，就得到所需的初值。 tests/fixtures/hello.S L4–16 ↗ _start: lui t0, 0x10000 # UART data register lla t1, scratch ld t2, 0(t1) bnez t2, fail lla t1, message loop: lbu t2, 0(t1) beqz t2, done sb t2, 0(t0) addi t1, t1, 1 j loop done: 程式先讀 scratch。非零就進入失敗分支。接著 LBU 把字串第一個 byte 0x48 放入 t2，SB 對 UART 寫一次，指標加一。遇到 NUL 時不傳送該 byte。這個實驗同時覆蓋入口、資料段、BSS、條件分支、位元組交易與停止條件。"
 ],
 [
  "book/15-elf.html#s4",
  "15  從 ELF 到第一個字元",
  "自我檢查",
  "把第二段的 p_filesz 改成 25，p_memsz 仍為 24，第一個失敗點在哪裡？ 展開解答 Loader 在建立可執行映像時拒絕該段。Guest 還沒有取指，因此不會留下 Guest Trap。"
 ],
 [
  "book/16-direct.html#s1",
  "16  裝置樹與 Direct Boot",
  "三類交接資料",
  "Direct 模式將核心 ELF 載入 128 MiB RAM，頂部 2 MiB 留給裝置樹。以 WUWAOS 為例，PC 為 0x80200000 。a0 是 Hart ID 0，a1 是 0x87e00000 。這兩個值傳遞「我是誰」與「硬體資訊在哪裡」。第三類資料是 CPU 本身的初始狀態。 src/machine.cpp L119–125 ↗ hart_.write_register(11, ram_base + dtb_offset); auto &c = hart_.csrs(); c.mode = Mode::Supervisor; c.reg[csr_addr::kMedeleg] = 0xb1ff; // Exception delegation, excluding S-mode ECALL. c.reg[csr_addr::kMideleg] = status::supervisor_irqs; c.reg[csr_addr::kMcounteren] = 7; } else { 核心從 S-mode 開始。 medeleg=0xb1ff 保留 S ECALL 給上層處理， mideleg=0x222 指派監督者的三種中斷， mcounteren=7 開放三個計數器的下層存取。中斷仍須由核心設定向量和開關。"
 ],
 [
  "book/16-direct.html#s2",
  "16  裝置樹與 Direct Boot",
  "讀一棵攤平的樹",
  "FDT 是 Flattened Device Tree，DTB 是傳遞它的二進位檔。依 DTSpec 二進位格式 ，欄位使用大端序。從記憶體依序讀到 d0 0d fe ed 代表 magic 0xd00dfeed 。若直接以 Guest 的 LW 讀取，低位在前會得到 0xedfe0dd0 ，需轉換端序。 src/device_tree.cpp L53–59 ↗ for (auto v : {0xd00dfeedu, 56 + n + s, 56u, 56 + n, 40u, 17u, 16u, 0u, s, n}) word(result, v); result.resize(56); result.insert(result.end(), nodes.begin(), nodes.end()); result.insert(result.end(), names.begin(), names.end()); return result; } 此處 n 是結構區長度，s 是字串區長度。前 40 bytes 為 header，接著 16 bytes 是結束保留清單的零值對。結構區從 56 開始，使用開始節點、屬性、結束節點與結束標記。屬性名稱以字串表偏移參照。解析時先核對 totalsize，再依區段邊界走訪。 節點 關鍵資訊 消費者 memory 基址 0x80000000，長度 0x08000000 實體頁配置器 cpus / cpu@0 10 MHz、rv64imac_zicsr_zifencei、Sv39 時間換算、CPU 初始化 CPU interrupt-controller phandle 1 PLIC、CLINT 的目的端 plic@c000000 phandle 2，31 個來源，連到 1 的 IRQ 9 外部中斷驅動 uart@10000000 ns16550a、3686400 Hz、父節點 2 的來源 10 序列埠驅動 virtio@10001000 有磁碟才宣告，父節點 2 的來源 1 磁碟驅動 clint@2000000 僅 Firmware，連到 1 的 IRQ 3 與 7 M-mode 韌體 phandle 是樹中的識別碼。以 UART 為例，10 是 PLIC 內部來源號，9 是 CPU 的外部中斷原因碼。查表的兩次跳轉說明了為何 scause 不能直接當裝置號。"
 ],
 [
  "book/16-direct.html#s3",
  "16  裝置樹與 Direct Boot",
  "一次 S-mode ECALL",
  "SBI 是監督者向更高權限環境請求服務的介面。Direct 只提供以下小集合。a7 放擴充編號，a6 放功能號，a0 傳入第一個參數。返回時 a0 放錯誤碼、a1 放結果。 src/direct_boot.cpp L4–20 ↗ void direct_sbi(Hart &h, std::uint64_t &deadline) { constexpr auto base = 0x10u, timer = 0x54494d45u; const auto ext = h.read_register(17), fn = h.read_register(16), arg = h.read_register(10); std::uint64_t error = 0, value = 0; if (ext == base && fn <= 6) { if (fn == 0) value = 2; // SBI 0.2 if (fn == 3) value = arg == base || arg == timer; } else if (ext == timer && fn == 0) deadline = arg; else error = static_cast<std::uint64_t>(-2); h.write_register(10, error); h.write_register(11, value); h.set_pc(h.pc() + 4); } BASE 的編號是 0x10 ，功能 0 回傳 2，表示版本 0.2。功能 3 探測 BASE 和 TIME，功能 1、2、4 至 6 回傳零值。TIME 的編號 0x54494d45 對應 ASCII 的 TIME，功能 0 設定絕對期限。其他組合回報 −2。服務結束後 PC 增加 4，U-mode ECALL 仍走 Guest 的例外路徑。"
 ],
 [
  "book/16-direct.html#s4",
  "16  裝置樹與 Direct Boot",
  "自我檢查",
  "目前時間為 30000 ticks，想在 2 ms 後觸發計時器，a0 應填多少？ 展開解答 10 MHz 每毫秒前進 10000 ticks。絕對期限為 30000 + 20000 = 50000。若填 20000 就已經過期。"
 ],
 [
  "book/17-firmware.html#s1",
  "17  從 Reset ROM 到 WUWAOS",
  "開機前，哪些資料已在 RAM？",
  "Host 準備不超過 2 MiB 的非空原始 FW_DYNAMIC、剛好 32 MiB 的唯讀 Flash 映像，以及可寫的磁碟後端。Machine 把韌體放在 RAM 底部，建立 DTB，映射 ROM、Flash、CLINT、PLIC、UART 和 VirtIO。此時 PC 還在 0x1000 ，核心 ELF 留在檔案系統中。 0x1000 Reset ROM 0x80000000 OpenSBI 0x20000000 Flash Loader VirtIO 讀 WUFS 0x80200000 核心"
 ],
 [
  "book/17-firmware.html#s2",
  "17  從 Reset ROM 到 WUWAOS",
  "六條指令的工作",
  "src/memory/rom.cpp L5–29 ↗ Rom Rom::reset_rom(std::uint64_t firmware, std::uint64_t dtb) { std::vector<std::uint8_t> image(4096); unsigned cursor = 0; auto emit = [&](std::uint64_t value, unsigned size = 8) { for (unsigned i = 0; i < size; ++i) image[cursor++] = static_cast<std::uint8_t>(value >> (8 * i)); }; emit(0x00000617, 4); // auipc a2,0 emit(0x02860613, 4); // addi a2,a2,40 emit(0xf1402573, 4); // csrr a0,mhartid emit(0xff863583, 4); // ld a1,-8(a2) emit(0xff063283, 4); // ld t0,-16(a2) emit(0x00028067, 4); // jr t0 emit(firmware); emit(dtb); // OpenSBI fw_dynamic_info v2: magic, version, next address/mode, options, boot hart. emit(0x4942534f); emit(2); emit(flash_base); emit(1); emit(0); emit(0); return Rom(std::move(image)); } template <class T> MemoryResult<T> Rom::read(std::uint64_t a, AccessType type) const { ROM 前 24 bytes 由六條 32 位指令構成。以 PC 為基準找出資料區，讀 mhartid 到 a0、DTB 地址到 a1，令 a2 指向 0x1028 。從 0x1018 取出韌體入口後跳轉。位置 0x1020 存放的是 DTB 的地址，樹本身仍在 RAM 頂端附近。 依照 OpenSBI v1.3 的 fw_dynamic_info ，本機器使用六個 RV64 欄位，每欄 8 bytes。 ROM 地址 值 語義 0x1028 0x4942534f 格式識別，低位元組起為 OSBI 0x1030 2 資料版本 0x1038 0x20000000 下一段程式的入口 0x1040 1 下一段以 S-mode 執行 0x1048 0 選項 0x1050 0 開機 Hart"
 ],
 [
  "book/17-firmware.html#s3",
  "17  從 Reset ROM 到 WUWAOS",
  "M-mode 建立下層執行環境",
  "OpenSBI 是在 Hart 上逐條執行的 Guest 程式。它解析 DTB、探測 CSR、設定 PMP 和中斷委派，然後轉交 S-mode。若只看到 OpenSBI 的早期輸出，先查它辨認的記憶體、下一站地址與模式。錯誤的 PMP 邊界可能直到 S-mode 第一次取 Flash 指令時才顯現。 系統執行期間 OpenSBI 仍可收到 M-mode Trap。例如核心設定計時器的 ECALL 進入韌體，韌體操作 CLINT，再把到期事件傳往 S-mode。第 16 章的 direct_sbi 僅用於 Direct 模式。"
 ],
 [
  "book/17-firmware.html#s4",
  "17  從 Reset ROM 到 WUWAOS",
  "Flash 如何找到檔案",
  "WUWAOS Bootloader 的交接程式 在 Flash 中執行。它辨認 VirtIO 裝置、協商佇列、發送區塊讀取，再依 WUFS 目錄找到 /boot/kernel.elf 。VirtIO 只看得到磁區、長度和實體緩衝區，檔名的意義完全在 Guest 端。 接著由 Guest 解析 ELF、把可載入段放入 RAM、準備核心入口並交接。核心會自行初始化頁表、驅動與檔案系統。看到 boot: entering kernel 只證明 Loader 已準備跳轉。還要看到核心的 Sv39 訊息、掛載結果與 wuwaos/> ，才能確認後面的環節。"
 ],
 [
  "book/17-firmware.html#s5",
  "17  從 Reset ROM 到 WUWAOS",
  "自我檢查",
  "保留相同韌體與 Flash，只在磁碟副本移除核心檔名。預期最後能到哪一步？ 展開解答 OpenSBI 和 Flash 程式仍能執行。Loader 讀得到檔案系統，卻找不到 /boot/kernel.elf，應報 missing 並停在交接前。第 19 章提供可重現的對照實驗。"
 ],
 [
  "book/18-tools.html#s1",
  "18  命令列與組語工作臺",
  "先選擇入口",
  "入口 第一個程式 預設預算 適合的問題 wuwacp PROGRAM.elf 裸機 ELF 100 萬槽 UART 和斷點是否正常 wuwacp --direct KERNEL.elf S-mode 核心 1 億槽 略過韌體後核心能否初始化 wuwacp --firmware FW.bin Reset ROM 2 億槽 韌體與磁碟交接是否正常 wuwacp_workbench IMAGE.bin 平坦機器碼 由命令決定 哪一條指令改了暫存器 CLI 的 ELF 檔上限是 16 MiB。兩種系統模式可以在模式選項之後、檔名前加 --console 。此時預設無限執行，Ctrl+] 離開。若另給 --max-steps N ，仍以正整數 N 作為執行上限。Direct 可加 --disk IMAGE ，Firmware 必須同時提供 --flash IMAGE --disk IMAGE 。請為每個執行中的模擬器準備獨立可寫磁碟副本。"
 ],
 [
  "book/18-tools.html#s2",
  "18  命令列與組語工作臺",
  "輸入和輸出的時間線",
  "--rx TEXT 用於可重複的測試。Bare 一次排入整串，受 16 bytes FIFO 容量限制。系統模式分批補入，CLI 每批最多執行 4096 槽。Firmware 的預排輸入會等到觀察到 CPU 離開 M-mode。若正在測試提示符和人機互動，仍應逐次等待 Guest 回應。 src/main.cpp L184–194 ↗ if (!rx_ready && machine.hart().csrs().mode != wuwacp::Mode::Machine) rx_ready=true; if (system && !input.empty() && rx_ready) { auto n = std::min(input.size(), wuwacp::Uart::receive_capacity - machine.rx_pending()); if (machine.enqueue_rx({reinterpret_cast<const std::uint8_t *>(input.data()), n})) input.remove_prefix(n); } auto count = unlimited ? 4096u : system ? std::min(4096u, budget) : budget; retired += machine.run(count); if (!unlimited) budget -= count; } stdout 是 UART，stderr 包含 retired、PC 與停止原因。離開碼 0 可表示裸機斷點或使用者退出，1 是其他裸機 Trap，2 是參數、映像或執行環境錯誤，3 是執行預算耗盡。若 Guest 已進入 shell 並等待輸入，3 也可能是預期結果。"
 ],
 [
  "book/18-tools.html#s3",
  "18  命令列與組語工作臺",
  "組譯器與執行器的分界",
  "桌面介面需要 Python 3.10 以上、Tkinter 和 GNU RISC-V binutils。組譯工具會在 Host 執行，只開啟可信任的組語檔。Linux 可使用 binutils-riscv64-linux-gnu。若安裝在其他路徑，透過 --tool-prefix 指定含末尾連字號的完整前綴。 cmake --build build/release --target wuwacp_workbench python -m workbench.app --runner build/release/wuwacp_workbench 組語與標籤 as 物件檔 ld 指派地址 objcopy 平坦映像 Runner 快照 Tk 顯示 連結腳本把程式放在 0x80000000 。objdump 提供指令與原始行對照。Runner 載入 2 bytes 至 960 KiB 的映像，設定 sp 為 0x80100000 ，留下頂部 64 KiB 給堆疊。這是配置慣例，執行中的程式仍可能把堆疊寫壞。"
 ],
 [
  "book/18-tools.html#s4",
  "18  命令列與組語工作臺",
  "實驗一筆輸入的生命週期",
  "打開 雙字元回送範例 ，按 Assemble。先觀察 PC 和 sp。 在 UART RX 送出 BC。逐次 Step，分辨讀 LSR 與讀 RBR 的差異。前者查狀態，後者才消耗資料。 按 Run，每次最多執行 100000 條。核對 UART TX 的 BC 和斷點。再按 Reset，檢查載入時的 RAM 與暫存器。改過來源需重新組譯。 若直接啟動 Runner，啟動時先取得 JSON 快照。 step 、 run N 、 reset 控制執行， rx 4243 排入 B 與 C， memory 80000000 讀取 16 bytes RAM， quit 結束。快照讓前端能比較 PC、暫存器和 UART 輸出，無須自己實作指令。"
 ],
 [
  "book/18-tools.html#s5",
  "18  命令列與組語工作臺",
  "自我檢查",
  "為什麼 memory 10000000 不適合用來觀察上一筆傳送字元？ 展開解答 memory 只讀 RAM。UART 偏移 0 的讀取還會取走 RX 資料，與先前寫入的 TX 無關。應從 TX 面板或快照的 UART 記錄觀察。"
 ],
 [
  "book/19-lab.html#s1",
  "19  實驗室︱驗證磁碟開機",
  "準備相同條件",
  "先完成第 15 章的 Release 建置。以下以 Windows PowerShell 配合 Ubuntu WSL 為例。相鄰目錄 ../WUWAOS 使用版本 64b6640 和該專案的工具鏈，在該目錄執行 make build/boot-flash.img build/kernel-disk.elf 。回到 WUWACP，確認 Ubuntu 已安裝含 generic FW_DYNAMIC 的 QEMU。需要自己的韌體與磁碟，本站不提供這些二進位檔。 New-Item -ItemType Directory -Path build/book-lab -ErrorAction Stop wsl -d Ubuntu -- cp /usr/share/qemu/opensbi-riscv64-generic-fw_dynamic.bin build/book-lab/fw.bin python ../WUWAOS/tools/make_disk.py --image build/book-lab/boot.img --kernel ../WUWAOS/build/kernel-disk.elf 使用全新的目錄。若目錄已存在，請換名並同步調整以下路徑。記下各映像 SHA-256，與章末 FIRMWARE.md 的版本紀錄比對。檔案系統寫入後，映像雜湊可能改變。"
 ],
 [
  "book/19-lab.html#s2",
  "19  實驗室︱驗證磁碟開機",
  "正向實驗與反向對照",
  "python tests/firmware.py build/release/wuwacp.exe build/book-lab/fw.bin ../WUWAOS/build/boot-flash.img build/book-lab/boot.img python tests/firmware.py build/release/wuwacp.exe build/book-lab/fw.bin ../WUWAOS/build/boot-flash.img build/book-lab/boot.img --missing-kernel 測試程式各建立一份暫存磁碟。第一組依序找 OpenSBI、Flash Loader、核心、WUFS 掛載、echo、ls、ps 和最後的提示符，並要求磁碟診斷沒有 I/O 和協定錯誤。第二組更動副本的目錄項，要求缺檔訊息出現，而且不可進入核心。兩組使用有限預算，模擬器退出碼應為 3，Python 完成判定後才回傳測試結果。 版本 57f5cf6、Windows、OpenSBI v1.3 執行槽上限 實測退休指令 結果 完整磁碟 150000000 123782233 PASS 缺少核心 10000000 4136512 PASS 這些數字只描述此版本和輸入。退休指令數表示工作量，elapsed_ns 包含 Host 執行成本。不要用一次測得的牆鐘時間推算 Guest 時脈。"
 ],
 [
  "book/19-lab.html#s3",
  "19  實驗室︱驗證磁碟開機",
  "互動觀察與定位",
  "Copy-Item build/book-lab/boot.img build/book-lab/session.img ./build/release/wuwacp.exe --firmware --console build/book-lab/fw.bin --flash ../WUWAOS/build/boot-flash.img --disk build/book-lab/session.img 等待每次提示符後再依序輸入 echo phase7 、 ls 、 ps ，最後按 Ctrl+]。若想排除早期開機因素，可另備一份磁碟，用 ./build/release/wuwacp.exe --direct --console ../WUWAOS/build/kernel.elf --disk build/book-lab/direct.img 。Direct 需要額外建置該 ELF。兩條路徑的中斷與計時環境也有差異。 最後可見的現象 下一筆觀察 相關章 CLI 立即離開，碼 2 檔案形式、Flash 大小與參數順序 15、18 完全沒有字元，預算耗盡 PC 是否走出 Reset ROM，a1、a2 的值與 UART 地址 10、16、17 OpenSBI 已辨認下一站 S-mode 取 Flash 的 PMP 權限與 Trap 值 06、09 Loader 找不到磁碟 掃描的 DeviceID、協商狀態與 QueueReady 13 磁碟無進展 avail 與 used 差、status、IRQ ACK、PLIC complete 12、14 進入核心後停止 satp 切換、首個取指映射與 stval 06、08 能輸入卻無法切換工作 mtimecmp、MTIP、STIP、SIE 與排程輸出 05、11"
 ],
 [
  "book/19-lab.html#s4",
  "19  實驗室︱驗證磁碟開機",
  "單獨量測一種硬體",
  "cmake --build build/release --target bench_mmu ./build/release/tests/bench_mmu 10 將 mmu 替換為 cpu、csr、privilege、ram、bus、uart、timer、plic、block、machine、pmp、clint 或 rom 可選跑其他項目。數字指定重複次數。看 PASS / FAIL，再看 runs、elapsed_ns 和 guest_retired。純裝置測試可能沒有執行 Guest 指令。各工具獨立執行，平常建置不會自動跑整套測試。"
 ],
 [
  "book/19-lab.html#s5",
  "19  實驗室︱驗證磁碟開機",
  "如何讀 QEMU 比對",
  "本版紀錄中的 QEMU 8.2.2 也到達 shell，下一站與 DTB 地址一致。但 QEMU 使用 PLIC context 1、95 個來源，本機為 context 0、31 個來源，回報的特權版本亦有差異。比對時應先對齊硬體描述，再比較同一事件的架構結果。完整 ISA 差分、其他韌體版本與 Flash 寫入驗證列為 NOT_RUN。Flash 寫入本身不在目前模型內。"
 ],
 [
  "book/19-lab.html#s6",
  "19  實驗室︱驗證磁碟開機",
  "自我檢查",
  "正向測試的 UART 已出現一次提示符，為何腳本仍可能報 FAIL？ 展開解答 腳本還檢查命令回顯、輸出順序、磁碟錯誤、末尾提示符與非零退休數等條件。找第一個 Missing stage，對照實際 UART 尾端，才能區分介面變動與硬體失敗。"
 ],
 [
  "book/20-reference.html#s1",
  "20  查表篇︱指令、CSR 與例外",
  "如何查閱",
  "本書以 WUWACP 單 Hart 的實作為準。核對架構定義時，請查 RISC-V ISA 、 PLIC 、 VirtIO 1.2 以及 SBI 。規格允許的選項可能超過本平台。要確認一個行為，請同時檢查解碼條件、執行函式與相關測試。"
 ],
 [
  "book/20-reference.html#s2",
  "20  查表篇︱指令、CSR 與例外",
  "指令索引",
  "按助記符排序。第一欄連到解碼器的名稱表，第二欄連到執行分派。壓縮指令展開後可能共用相同操作。組譯器的別名也可能沒有獨立項目，例如 ret 可用 jalr 表達。名稱表本身無法證明所有編碼或權限情境都已驗證。 Mnemonic Opcode add Add addi Addi addiw Addiw addw Addw amoadd.d AmoAddD amoadd.w AmoAddW amoand.d AmoAndD amoand.w AmoAndW amomax.d AmoMaxD amomax.w AmoMaxW amomaxu.d AmoMaxuD amomaxu.w AmoMaxuW amomin.d AmoMinD amomin.w AmoMinW amominu.d AmoMinuD amominu.w AmoMinuW amoor.d AmoOrD amoor.w AmoOrW amoswap.d AmoSwapD amoswap.w AmoSwapW amoxor.d AmoXorD amoxor.w AmoXorW and And andi Andi auipc Auipc beq Beq bge Bge bgeu Bgeu blt Blt bltu Bltu bne Bne csrrc Csrrc csrrci Csrrci csrrs Csrrs csrrsi Csrrsi csrrw Csrrw csrrwi Csrrwi div Div divu Divu divuw Divuw divw Divw ebreak Ebreak ecall Ecall fence Fence fence.i FenceI jal Jal jalr Jalr lb Lb lbu Lbu ld Ld lh Lh lhu Lhu lr.d LrD lr.w LrW lui Lui lw Lw lwu Lwu mret Mret mul Mul mulh Mulh mulhsu Mulhsu mulhu Mulhu mulw Mulw or Or ori Ori rem Rem remu Remu remuw Remuw remw Remw sb Sb sc.d ScD sc.w ScW sd Sd sfence.vma SfenceVma sh Sh sll Sll slli Slli slliw Slliw sllw Sllw slt Slt slti Slti sltiu Sltiu sltu Sltu sra Sra srai Srai sraiw Sraiw sraw Sraw sret Sret srl Srl srli Srli srliw Srliw srlw Srlw sub Sub subw Subw sw Sw wfi Wfi xor Xor xori Xori"
 ],
 [
  "book/20-reference.html#s3",
  "20  查表篇︱指令、CSR 與例外",
  "CSR 編號",
  "列出 csr.hpp 中具名的 12 位地址常數。權限欄位顯示編碼要求的最低層級，還要套用第 5 章的計數器、委派與狀態限制。編碼允許寫入的暫存器仍可有唯讀位元。PMP 的區間另由 pmp.cpp 處理，RV64 使用 pmpcfg0、pmpcfg2 與 pmpaddr0 至 pmpaddr15。 地址 CSR 最低權限 編碼 0x100 sstatus S RW 0x104 sie S RW 0x105 stvec S RW 0x106 scounteren S RW 0x140 sscratch S RW 0x141 sepc S RW 0x142 scause S RW 0x143 stval S RW 0x144 sip S RW 0x180 satp S RW 0x300 mstatus M RW 0x301 misa M RW 0x302 medeleg M RW 0x303 mideleg M RW 0x304 mie M RW 0x305 mtvec M RW 0x306 mcounteren M RW 0x340 mscratch M RW 0x341 mepc M RW 0x342 mcause M RW 0x343 mtval M RW 0x344 mip M RW 0xb00 mcycle M RW 0xb02 minstret M RW 0xc00 cycle U RO 0xc01 time U RO 0xc02 instret U RO 0xf11 mvendorid M RO 0xf12 marchid M RO 0xf13 mimpid M RO 0xf14 mhartid M RO"
 ],
 [
  "book/20-reference.html#s4",
  "20  查表篇︱指令、CSR 與例外",
  "同步例外",
  "先確認 cause 的 bit 63 為零。非零時請查第 6 章中斷表。取指類先看 EPC 與 tval 是否相差兩個 bytes，資料類先還原有效位址，再依對齊、頁表與實體端點逐層追查。 Code ExceptionCode 0 InstructionAddressMisaligned 1 InstructionAccessFault 2 IllegalInstruction 3 Breakpoint 4 LoadAddressMisaligned 5 LoadAccessFault 6 StoreAmoAddressMisaligned 7 StoreAmoAccessFault 8 EnvironmentCallFromUMode 9 EnvironmentCallFromSMode 11 EnvironmentCallFromMMode 12 InstructionPageFault 13 LoadPageFault 15 StoreAmoPageFault"
 ],
 [
  "book/20-reference.html#s5",
  "20  查表篇︱指令、CSR 與例外",
  "常用術語",
  "術語 在本書的含義 XLEN、Hart 整數暫存器位寬、本機唯一的硬體執行緒 PC、EPC 下一條取指位置、Trap 保存的返回位置 retire、slot 成功完成一條指令、模擬器的一次執行機會 VA、PA、offset 虛擬位址、實體位址、相對於頁或裝置基址的距離 VPN、PPN、PTE 虛擬頁號、實體頁號、頁表項 MMIO、DMA CPU 以位址操作裝置、裝置按實體地址搬移資料 IRQ、pending、claim 中斷請求、待服務狀態、控制器交出一個來源 FIFO、ring 先進先出佇列、以索引循環使用的固定陣列 SBI、FDT 監督者服務介面、攤平的硬體描述樹 ELF、WUFS 可執行檔容器、WUWAOS 使用的檔案系統"
 ],
 [
  "book/20-reference.html#s6",
  "20  查表篇︱指令、CSR 與例外",
  "實作檔案地圖",
  "由公開介面追到實作。部分模組共用標頭，例如 trap.cpp 實作 Hart 的成員。章末也列出與主題對應的獨立測試。 include/wuwacp/cpu/csr.hpp include/wuwacp/cpu/decoder.hpp include/wuwacp/cpu/exception.hpp include/wuwacp/cpu/executor.hpp include/wuwacp/cpu/hart.hpp include/wuwacp/cpu/pmp.hpp include/wuwacp/device_tree.hpp include/wuwacp/devices/clint.hpp include/wuwacp/devices/mmio.hpp include/wuwacp/devices/plic.hpp include/wuwacp/devices/timer.hpp include/wuwacp/devices/uart.hpp include/wuwacp/devices/virtio_block.hpp include/wuwacp/direct_boot.hpp include/wuwacp/elf_loader.hpp include/wuwacp/machine.hpp include/wuwacp/memory/memory_interface.hpp include/wuwacp/memory/mmu.hpp include/wuwacp/memory/physical_bus.hpp include/wuwacp/memory/ram.hpp include/wuwacp/memory/rom.hpp src/cpu/csr.cpp src/cpu/decoder.cpp src/cpu/executor.cpp src/cpu/hart.cpp src/cpu/pmp.cpp src/cpu/trap.cpp src/device_tree.cpp src/devices/clint.cpp src/devices/plic.cpp src/devices/timer.cpp src/devices/uart.cpp src/devices/virtio_block.cpp src/direct_boot.cpp src/elf_loader.cpp src/machine.cpp src/main.cpp src/memory/mmu.cpp src/memory/physical_bus.cpp src/memory/ram.cpp src/memory/rom.cpp src/workbench/main.cpp"
 ]
];
