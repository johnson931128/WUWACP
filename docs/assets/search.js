const handbook = [
 [
  "book/01-machine.html#intro1",
  "01  從一台電腦看懂 Machine",
  "一個程式怎麼變成一台電腦？",
  "想像你用 wuwacp.exe 載入一份準備好的系統磁碟，等到畫面出現 wuwaos/> 。這串字是命令提示符，意思是「可以打字了」。在後面輸入 ls ，就能列出虛擬磁碟裡的檔案和資料夾。結束模擬器，再用同一份磁碟開機，剛才正在執行的指令早已停了，存進磁碟的檔案卻還在。這兩件事怎麼能同時成立？ 把一台電腦拆成幾個問題就能理解。 接下來做什麼？ 處理器（CPU）會照著程式給的步驟做事。每個它看得懂的基本動作叫一條「指令」，例如把兩個數相加。RISC-V 就是一套約定，規定哪些數字代表哪些指令，以及做完後應該有什麼結果。 做到哪裡了？ CPU 裡有一些存放數字的小格子，叫「暫存器」。其中一個特殊的格子記住下一條指令在哪裡，叫程式計數器，簡寫 PC。 程式和資料放在哪裡？ 執行時放在記憶體（RAM）。你可以把 RAM 畫成一長排編好號碼的格子。每格放一個位元組，格子的號碼叫「位址」。記住格子的號碼，跟記住格子裡的值，是兩件事。 關掉後要留下什麼？ 磁碟保存檔案。WUWACP 用你電腦上的一個檔案，來保存虛擬磁碟上的一整排資料。這樣的檔案叫磁碟映像。下次掛回同一份映像，就能讀回先前成功存下的內容。 現在拿一張紙，寫下「下一步在第 100 格」「暫存器 x1 存 2」「暫存器 x2 存 3」。假設第 100 格起放的是「把兩數相加，放到暫存器 x3」這條指令，占四格。你把 5 寫進 x3，再把下一步改成 104。你剛剛就用紙筆模擬了 CPU 的一步。 WUWACP 用 C++ 寫成。它也把這些數字記下來，每次讀一條、判斷意思、更新結果，再回頭讀下一條。這種執行方式叫 直譯 。遇到作業系統程式，仍然用同一套規則。一個名叫 Machine 的物件負責把 CPU、記憶體和裝置接在一起。這裡的「物件」可以先理解成一份資料，加上操作這份資料的方法。"
 ],
 [
  "book/01-machine.html#intro2",
  "01  從一台電腦看懂 Machine",
  "讓第一個 A 出現在螢幕上",
  "假設我們寫了一個很短的程式，只做一件事，印出 A。電腦裡的每格資料只有數字，所以雙方得先約好怎麼解讀。依照稱為 ASCII 的字元編碼表，大寫 A 的數字是 65。 程式先把 65 放進一個暫存器，暫時叫它 t1 。 程式把 送出字元的位置 放在另一個暫存器 t0 。這台機器約定，寫到 0x10000000 （先把這串看成一個位置編號，下一節會教你讀）就能把資料送給序列埠。序列埠是負責依序收發資料的裝置，在圖上叫 UART。這裡假設它處於一般收發模式。 CPU 執行「把 t1 的一格資料，寫到 t0 指的位置」。匯流排（Bus）按照位址找到負責的裝置。這個號碼分給了 UART，所以 UART 接到 65。 UART 把 65 交給主機的輸出程式。終端機依照編碼顯示 A。換成 66 就會出現 B。若把目的地改成可寫的 RAM，65 只會留在那一格，螢幕上什麼都不會出現。 CPU 準備 65 匯流排查位址 UART 送出 65 終端機顯示 A 這個例子裡， 位址決定誰收到，數值決定它收到什麼 。第 7 章會讓你自己換位址，第 10 章再把方向反過來，看按下鍵盤後資料怎麼回到程式。"
 ],
 [
  "book/01-machine.html#intro3",
  "01  從一台電腦看懂 Machine",
  "看到 0x、bit、byte，先看這裡",
  "一個只能填 0 或 1 的位置叫一個位元（bit）。八個位元合成一個位元組（byte），能表示 0 到 255。從右邊數起，八個位置分別代表 1、2、4、8、16、32、64、128。把有填 1 的位置加起來，就知道它記的是多少。 同一個數字 怎麼讀 01000001 二進位。右起第 1 和第 7 格是 1，所以是 1 + 64 65 平常使用的十進位 0x41 十六進位。4 組 16 加 1，所以也是 65 0x 是在提醒你後面的數字使用十六進位。從 0 數到 9，再用 A、B、C、D、E、F 代表 10 到 15，下一個數寫作 0x10 。四個位元剛好能寫成一個十六進位數字，所以把 0100 0001 分成兩組就得到 41 。工程師寫長位址時喜歡這種短寫法。 本書提到 bit 0 時，指的是最右邊那格。1 KiB 等於 1024 bytes，1 MiB 等於 1024 KiB。這些單位描述容量。RV64 的 64 則表示一般整數暫存器有 64 個位元，一格暫存器能裝下八個位元組。 第一次閱讀可以先跳過程式碼。 下面的硬體圖先跟著 Hart（執行指令的部分）走到 Bus，再走到 UART。想先看整台電腦怎麼開機，可以直接讀 第 17 章 。想知道剛才那一步加法怎麼做，接著讀 第 2 章 。"
 ],
 [
  "book/01-machine.html#trace",
  "01  從一台電腦看懂 Machine",
  "互動圖解",
  "把 65 送到哪裡？ 先選目的地，再看同一筆資料為什麼會有兩種結果。這裡假設位址不用翻譯，UART 已能傳送。"
 ],
 [
  "book/01-machine.html#s1",
  "01  從一台電腦看懂 Machine",
  "先分清兩台電腦",
  "你在 Windows 執行 wuwacp.exe 。Windows 與真正執行 C++ 的處理器合稱 Host（主機） 。這個行程在自己的記憶體裡維護另一台電腦的狀態。它有 RISC-V 的程式計數器、暫存器、RAM 和裝置。執行在裡面的程式，例如 WUWAOS，稱為 Guest（客體） 。 回頭看剛才印 A 的第三步。用組語寫就是 sb t1, 0(t0) 。 sb 是 store byte（存一個位元組）， t1 提供數字 65， 0(t0) 表示從 t0 取出位址，再加 0。這個號碼屬於虛擬電腦。Windows 和 WUWACP 各有自己的位址安排，模擬器必須查虛擬電腦的分配表，才知道要呼叫哪個裝置。 FIG. 01 / FIRMWARE MODE 匯流排 Bus Hart 執行指令 MMU 換算位址 RAM 存放程式資料 CLINT 計時與通知 UART 收發文字 VirtIO 讀寫磁碟 PLIC 選出中斷來源 ↑ 中斷 點選方塊看它怎麼運作。實線是處理器讀寫資料的路徑，虛線是裝置提醒處理器有事待辦的路徑。 圖中的實線表示要求的去向。反向通知另走中斷路徑。磁碟可透過 DMA 直接存取 Guest RAM。這兩條路都不需要 Guest 重新執行一條資料搬運指令。"
 ],
 [
  "book/01-machine.html#s2",
  "01  從一台電腦看懂 Machine",
  "誰保存哪些狀態",
  "狀態 就是下一步還需要記住的資訊。例如在輸入 A 以後、程式讀走以前，A 必須留在 UART 的接收區。要看懂下面的表，可以先把工作分成三組。 執行程式。 Hart 記住進度。CSR 是設定權限與記錄事件的特殊暫存器。MemoryInterface 是約定好的一組讀寫方法，讓 Hart 不必知道資料最後放在哪裡。 找到資料。 程式眼裡的位置可能和真正放資料的位置不同。Mmu 負責查一份對照表（頁表），把前者換成後者。Bus 再依結果轉交給裝置。 跟外界接觸。 前端是你實際操作的視窗或命令列。Platform 收攏這台虛擬電腦配備的硬體。上圖只畫處理器的讀寫和通知，開機另用唯讀記憶體 ROM 和 Flash，磁碟也可以直接搬資料到 RAM。 物件 輸入 擁有或更新的狀態 Machine 映像、模式、輸出函式、磁碟路徑 Hart、平台實例、最後一次 step 結果 Hart 一個 MemoryInterface PC、32 個整數暫存器、CSR、原子保留、等待狀態 Platform 配置與裝置映像 RAM、ROM、Bus、UART、Timer、CLINT、PLIC、選用的 Block Mmu Bus 與 CSR 的參照 依當下控制位重新走訪頁表，不保留翻譯快取 前端 Host 鍵盤、檔案與選項 終端輸出、執行預算或 Workbench 顯示紀錄 例如 UART 只需要有一份。Platform 負責建立並保留它，Bus 只記得去哪裡找到它，這叫「參照」。如果重新建立了一個 UART，卻忘了更新 Bus 的紀錄，CPU 可能仍在找舊的那份。重置時，Machine 會直接清理既有裝置的狀態。"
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
  "為什麼有三種開機方式？",
  "測一條加法，載入一小段程式就夠了，這是 Bare（裸機）。想試作業系統核心，可以請模擬器直接把核心放進記憶體，這是 Direct。想知道這顆磁碟能否自行開機，則選 Firmware，讓韌體和載入程式從頭工作。 表中 M 表示韌體使用的最高權限，S 表示核心使用的權限。ELF 是可執行檔格式，entry 是從哪裡開始跑。Trap 是 CPU 遇到事件時的交接動作，ECALL 是程式主動要求交接的指令。核心向韌體請求服務的約定叫 SBI。 第 16 章 會用設定鬧鐘示範。 模式 初始狀態 誰處理例外 適用場景 Bare 1 MiB，M，預設 RAM 起點或 ELF entry 遇 Trap 停下供觀察 組語、裸機 ELF Direct 128 MiB，S，核心 ELF entry Guest Trap，S 態 ECALL 由最小 SBI 接手 核心開發 Firmware 128 MiB，M，PC = 0x1000 Guest Trap，OpenSBI 也在 Guest 執行 完整磁碟開機 在 Bare 模式，執行 ebreak 後再次 Run 仍停在原處。系統模式則可前往處理常式。磁碟重置只清除傳輸狀態，已寫入的檔案內容保留。"
 ],
 [
  "book/01-machine.html#s5",
  "01  從一台電腦看懂 Machine",
  "自我檢查",
  "如果 run(100) 回傳 63，是否代表模擬器漏掉 37 條指令？ 展開解答 不一定。先看模式。Bare 可能提前遇到 Trap。系統模式可能經歷中斷進入、同步例外或 WFI 等待。沒有每個槽位的事件紀錄，單憑差額不能反推出唯一原因。"
 ],
 [
  "book/02-hart.html#intro1",
  "02  一條指令的一生",
  "先當一次 CPU",
  "下方這行寫法叫 組合語言 ，也常簡稱組語。它把機器指令寫成人能辨認的動作和名稱。先用手指從左往右讀一次。 addi a0, zero, 42 add 是加法， i 表示有一個數直接寫在指令裡，稱為「立即數」。逗號隔開三個欄位。第一個 a0 是要放答案的格子，第二個 zero 是永遠讀出 0 的格子，最後是數字 42。所以整行的意思是「算 0 + 42，把答案放進 a0」。 要追蹤的東西 這一步以前 這一步以後 存放下一條指令位址的 PC 0x80000000 0x80000004 存放答案的 a0 假設為 9 42，舊值 9 被換掉 永遠為零的 zero 0 0 記憶體裡的指令 13 05 a0 02 同樣四個位元組 為什麼 PC 加 4？這條指令剛好占四格，下一條從第五格開始。換成占兩格的指令就只加 2。遇到跳轉時，下一個位置由指令指定。 實際上 CPU 只讀到最後一列的四個數字。把它們拿回來叫「取指」，分辨動作、要讀哪格、答案放哪格叫「解碼」，真的做加法並存入答案叫「執行」。下面的原始碼處理的是第一個問題，怎麼知道要拿兩格還是四格？ 這裡還有一個容易看錯的地方。 a0 在組語那行是暫存器的名字，在四個十六進位數字裡則是值 0xa0 。兩個地方碰巧長得一樣。"
 ],
 [
  "book/02-hart.html#trace",
  "02  一條指令的一生",
  "互動圖解",
  "四個位元組怎麼變成 42？ 跟著一條加法走。圖中分開畫出處理器的工作步驟，取指經過的匯流排合併在箭頭裡。"
 ],
 [
  "book/02-hart.html#s1",
  "02  一條指令的一生",
  "Hart 是什麼",
  "Hart 是一條能獨立執行指令的硬體執行緒。WUWACP 目前只有 hart 0。這表示某個時刻只有一份正在使用的程式計數器（PC）和通用暫存器（GPR）。通用暫存器共有 32 個，編號 x0 到 x31。為了方便人閱讀，組語還替它們取了名字，例如 x10 就是 a0。 那為什麼 WUWAOS 能同時開好幾個程式？一個執行中的程式連同它的資料和進度，稱為行程。核心裡的排程器負責決定下一個輪到誰。換人時先把舊進度記在 RAM，再載入另一個工作的進度，於是每個工作都能接著上次的位置繼續做。 名稱 用途 追蹤程式時的問題 PC 下一次要取指的位置 這次跳轉的目標在哪裡？ x0 / zero 永遠讀到零，寫入忽略 這條指令仍會產生其他副作用嗎？ x1 / ra、x2 / sp 返回地址與堆疊指標 函式如何返回，區域資料放在哪裡？ x5–x7 / t0–t2 暫存值 哪個暫存器存裝置地址？ x10–x17 / a0–a7 參數與回傳值 是一般函式呼叫、開機交接，還是 ECALL？"
 ],
 [
  "book/02-hart.html#s2",
  "02  一條指令的一生",
  "先讀 16 位元的原因",
  "RISC-V 有不同的指令組合。看到 RV64IMAC 時，64 代表整數暫存器寬度，I 是基本整數指令，M 加入乘除，A 加入可在單次操作中讀取並更新資料的原子指令，C 則允許常見指令使用較短的編碼。 PC 必須是偶數。因為支援 C 壓縮指令，硬體先呼叫 read_u16(PC, Fetch) 。低兩位不為 11 時，使用 16 位解碼器。其餘路徑再讀 PC+2 的半字，組成 raw = low | (high << 16) ，交給 32 位解碼器。本版本不支援更長指令。 PC 與對齊檢查 讀低 16 位 必要時讀高 16 位 建立 DecodedInstruction 執行與更新 PC 以 PC = 0x1ffe 為例，下一頁從 0x2000 開始。如果此處是 16 位指令，下一頁尚未映射也可以完成這一步。如果是 32 位指令，讀第二個半字時可能缺頁。此時原指令地址是 0x1ffe ，故障地址是 0x2000 。兩個數值都必須保留下來。 src/cpu/hart.cpp L131–145 ↗ const std::uint64_t high_addr = fetch_pc + 2ULL; const auto high_half = memory.read_u16(high_addr, AccessType::Fetch); if (!high_half.ok()) { clear_reservation(); return make_trap_result( fetch_pc, 0, 0, std::nullopt, TrapInfo{map_fetch_error(high_half.error), high_addr} ); } raw = static_cast<std::uint32_t>(low_half.value) | (static_cast<std::uint32_t>(high_half.value) << 16);"
 ],
 [
  "book/02-hart.html#s3",
  "02  一條指令的一生",
  "拆解 ADDI",
  "機器碼 0x02a00513 以小端序存成 13 05 a0 02 。依 I 型格式，低 7 位是 opcode，接著是目的暫存器 rd、功能碼 funct3、來源 rs1 與 12 位立即數。rs1 指定去哪裡拿第一個數，rd 指定答案放哪裡，opcode 和 funct3 一起告訴 CPU 這次要做的運算。把立即數從 12 位加長到 64 位時，需要保持原本的正負和大小。做法是把最高位複製到所有新添的位置，這叫「符號擴展」。例如十二個 1 表示 −1，擴展後六十四個 1 仍然表示 −1。最後與來源值相加，只留下低 64 位。 addi a0, zero, 42 的 rs1 是 x0，輸入必然為零。若 PC 原本是 0x80000000 ，成功後 x10 變成 0x2a ，PC 變成 0x80000004 。把 rd 換成 x0 時，指令仍然完成，PC 照常前進。"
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
  "book/03-isa.html#intro1",
  "03  整數、分支與壓縮編碼",
  "一個迴圈怎麼停下來？",
  "把 A、B、0 依序放在記憶體中。這裡約定 0 表示字串結束。假設 t1 已指向第一格， t0 已存好第 1 章 UART 的傳送位址。下面整段可以貼進 第 18 章的工作臺 。第一次看，先從 loop: 往下讀。 .text .globl _start _start: lui t0, 0x10000 lla t1, msg loop: lbu t2, 0(t1) beq t2, zero, done sb t2, 0(t0) addi t1, t1, 1 jal zero, loop done: ebreak .data msg: .asciz \"AB\" 開頭的 .text 指出程式區， .globl _start 讓工具找到開頭。 lui 將數字左移 12 位，得到 UART 的位址 0x10000000 。 lla 請組譯器準備好字串的位址。結尾的 .data 指出資料區， msg 是字串的位置， .asciz 會替 AB 在最後補一個 0。 loop 和 done 是替程式位置取的名字，叫標籤。組譯器會把這些名字換算成距離。 0(t1) 是「取 t1 裡的位址，再加 0」。若寫成 1(t1) ，就是看它旁邊那一格。 lbu 從記憶體讀一個位元組，放進 t2。第一次讀到 65。 beq 比較兩個值，相同就跳到 done。65 和 0 不相同，所以繼續往下。依條件選擇下一步叫「分支」。 sb 把 t2 最低的八個位元送給 UART。畫面出現 A。 addi 把 t1 加 1。改變的是 要讀的位置 ，原來的 65 沒有變成 66。 jal 跳回 loop。通常它也會留下回來的位置，但這裡把返回位置寫給永遠為零的暫存器，表示用不到它。 第二輪 t2 讀到 66，印出 B。第三輪讀到 0，這次分支成立，直接到 ebreak 。在裸機模式，這條指令讓模擬器停在斷點，方便我們查看結果。總共讀了三次、只寫出兩次。若漏掉第四步，程式就會一直印 A。 接下來的表格要回答另一個問題。CPU 看到的只有一串位元，它怎麼找出標籤代表的距離？表中 31:20 的意思是從編號 31 讀到編號 20，兩端都包含，共 12 位。"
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
  "有效地址由 rs1 加立即數得到。LB、LH、LW 分別讀 1、2、4 bytes 後做符號擴展。LBU、LHU、LWU 補零。LD 讀完整 8 bytes。SB、SH、SW、SD 只取 rs2 低端對應寬度。例子中的位元組 0x80 經 LB 變成 0xffffffffffffff80 ，經 LBU 則是 0x80 。"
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
  "book/04-atomic.html#intro1",
  "04  乘除、原子操作與保留狀態",
  "一顆 CPU 也會把數字算丟嗎？",
  "假設兩個程式共用同一個計數器，初值為 10。每個程式都要「讀取、加一、寫回」。作業系統可以先暫停甲，讓乙跑一陣子，再換甲回來，這叫工作切換。 順序 誰在做什麼 RAM 裡的數字 1 甲讀到 10，在自己的暫存器算出 11 10 2 甲暫停。乙也讀到 10，算出 11 並寫回 11 3 甲恢復，把早就算好的 11 寫回 11 兩次加一應該得到 12。問題出在甲恢復時仍然以為舊值有效。希望其他工作看不到一個動作做到一半的狀態，這個要求叫 原子性 。 本機有兩種做法。一種叫 AMO（原子記憶體操作），直接用一條指令完成讀取、運算和寫回。甲先完成後，乙就會從 11 開始算。另一種把工作拆成「先讀並留下記號」和「記號還在才寫入」。這兩條指令分別叫 LR 和 SC。若中途因中斷進入處理程式，本版會清掉記號。甲回來時 SC 會告訴它失敗，甲就能從頭讀取 11 再算一次。 要重試的是程式本身。 本章還有另一種容易算錯的問題。兩個各占 64 位的數相乘，完整答案可能需要 128 位。暫存器一次只能放一半，所以先看要取哪一半，再回來看共用計數器的程式。"
 ],
 [
  "book/04-atomic.html#s1",
  "04  乘除、原子操作與保留狀態",
  "乘法為什麼有四種",
  "「有號」表示資料允許負數，「無號」表示從零往上數。以四位為例， 1111 用無號解讀是 15，用電腦常用的二補數有號解讀則是 −1。原因是最高位在這種讀法裡算 −8，剩下三位加起來是 7。把這個數乘 2，兩種讀法會得到 30 和 −2。只看最低四位都會看到 1110 ，想分辨就得看更高的位元。 兩個 64 位數相乘，完整結果可以佔 128 位。MUL 留下低半部。MULH、MULHU、MULHSU 回傳高半部，分別使用有號乘有號、無號乘無號、有號乘無號。低半部相同並不意味高半部也相同。 把全一的暫存器乘以 2。若解讀為 −1，128 位乘積是 −2，高 64 位全一。若解讀為 2⁶⁴−1，高 64 位是 1。MULW 則只保留低 32 位再符號擴展。"
 ],
 [
  "book/04-atomic.html#s2",
  "04  乘除、原子操作與保留狀態",
  "遇到除以零怎麼辦？",
  "DIV 算商，REM 算餘數。用 17 除以 5，商是 3，餘數是 2。名字尾端加 U 表示用無號數來算。若除數變成 0，模擬器必須照 RISC-V 約定給出下表中的結果。 輸入 DIV / DIVU 的結果 REM / REMU 的結果 除數非零且無溢位 有號商朝零截斷，無號依整數除法 被除數減去商乘除數 除數為 0 該寬度全一 原被除數 最小有號數除以 −1 原最小值 0 最後一列只適用有號運算。C++ 的有號除法在這兩個特殊情形不能直接求值。先分支處理，才能讓 Guest 在各種 Host 上得到相同結果。DIVW、DIVUW、REMW、REMUW 即使先做無號運算，最後仍要符號擴展 32 位結果。"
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
  "book/05-csr.html#intro1",
  "05  特權模式與 CSR",
  "誰能決定下一個輪到誰？",
  "想像你同時執行一個不停做加法的程式和一個等鍵盤輸入的程式。這台機器一次只能執行一條指令。負責分配執行時間的那段程式叫 排程器 ，是作業系統核心的一部分。核心要先讓計時器約好時間，時間到時 CPU 才有機會暫停加法，讓排程器決定要不要換人。 如果加法程式也能把這個通知關掉，排程器就難以準時拿回控制權。於是 CPU 記住自己 目前以什麼身分執行 ，並在每次操作特殊設定時檢查身分。 以讀時間為例。假設一個普通程式想知道自己跑了多久，作業系統可以允許它看時鐘，同時禁止它改中斷開關。CPU 裡用來控制這些權限、記錄目前狀態的特殊格子，合稱 CSR（控制與狀態暫存器）。每個都有編號和名字。 time 記錄現在的虛擬時間。程式想讀它，要看上層有沒有開放。 scounteren 是核心用來開放下層讀取計數器的開關集合。它的 bit 1 管時間。上面還有一層 mcounteren ，兩邊都同意才行。 假設上層允許，但核心關掉 bit 1，普通程式再讀 time 就會發生「非法指令」例外。CPU 記下出錯位置，把控制權交給有權處理的程式。 下一章 會追蹤這次交接。 一個 CSR 往往放了好幾個開關。假設原值是二進位 0101 ，要開啟 bit 1 又不碰其他位，可以拿 0010 做 OR（任一邊是 1 就保留 1），得到 0111 。這種專門用來選定位元的數字叫 遮罩 。稍後的 CSRRS 指令就能這樣把選中的開關打開。"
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
  "S 地址 M 地址 關聯與用途 100 sstatus 300 mstatus S 只看到部分欄位。SIE=bit 1、SPIE=5、SPP=8、SUM=18、MXR=19 104 sie 304 mie 中斷局部使能，S 只看到 mideleg 委派的位元 144 sip 344 mip 中斷待處理。S 側僅允許寫已委派的 SSIP 105 stvec 305 mtvec Trap 入口基址與模式，bit 1 清零 140 sscratch 340 mscratch 軟體自用的暫存空間，常用來交換堆疊相關指標 141 sepc 341 mepc 返回 PC，最低位清零 142 scause、143 stval 342 mcause、343 mtval 原因碼與附加值 106 scounteren 306 mcounteren 僅保留低 3 位，依序控制 cycle、time、instret 180 satp 302 medeleg、303 mideleg 前者選頁表，後兩者分別委派例外和中斷，彼此不是別名 表中的地址均為十六進位。可以把 mstatus 裡的欄位分成幾組來記。 MIE 是 M 層的中斷總開關。進入處理程式時，MPIE 保存原本的開關值，MPP 保存先前以什麼身分執行。S 層對應的是 SIE、SPIE、SPP。 MPRV 讓 M 層讀寫資料時採用 MPP 所指的身分檢查權限。SUM 讓核心在其他權限也滿足時讀寫使用者頁面。MXR 讓可執行的頁也能當資料讀取。 TVM、TW、TSR 用來限制下層的特定操作，依序涉及頁表管理、等待中斷、從處理程式返回。 misa 的擴充集合固定，寫入可成功但不改變。這是一種 WARL 行為，即允許軟體寫入候選值，但讀回的是實作支援的合法值。"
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
  "book/06-trap.html#intro1",
  "06  例外、中斷與返回",
  "回來時，該不該重做剛才那一步？",
  "你在普通程式裡要求讀檔案，程式需要請核心去操作磁碟。它把請求資料準備好，執行一條 ecall ，意思是「請執行環境接手」。CPU 只能看見有人提出請求。是哪個檔案、能否讀取、要回什麼結果，仍要由核心的程式判斷。 CPU 暫停原本的指令流程，記下原因和位置，改從事先設定好的入口繼續執行。這整個交接動作通稱 Trap 。入口就是一個存放處理程式的位址。下面三種情形都可能走這條路，但回來時有個關鍵差別。 發生什麼事 交接時記下哪裡 處理完通常去哪裡 程式主動執行 ecall ecall 自己的位置 核心完成服務後，把返回位置移到下一條，避免再請求一次 讀取資料時找不到對應的記憶體頁 那條讀取指令的位置 若核心能補好對應關係，就回到原處再讀一次 兩條指令之間收到計時器通知 原本下一條要執行的位置 等原工作恢復時，從還沒做的那一步開始 前兩種是執行特定指令才發生的「例外」。第三種是從外部到來的「中斷」。當上層把某一類事件交給核心處理，這叫 委派 。 假設這次交給核心，讀紀錄時先找三個名字。 sepc 回答「在哪裡停下」， scause 回答「為什麼停下」， stval 提供額外線索，例如讀不到的那個資料位址。讀檔案的程式本身放在哪裡，跟它想讀哪裡，往往差很多。接下來的手算會把這三個格子填上實際數字。"
 ],
 [
  "book/06-trap.html#trace",
  "06  例外、中斷與返回",
  "互動圖解",
  "核心處理完，要回到哪裡？ 假設兩種事件都交給核心處理。比較同一個程式位置遇到不同事件時，返回位址有什麼差別。"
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
  "book/07-bus.html#intro1",
  "07  實體匯流排、RAM 與 ROM",
  "跟著兩筆寫入找收件人",
  "假設位址已經換算完成，CPU 要把 65 寫出去。你可以先把匯流排想成一張分配表。機器啟動時，每個硬體先登記自己負責哪一段號碼。當 CPU 提出要求，匯流排就去查表，找到負責的硬體，再把資料和位置交給它。 CPU 交來的位址 查到的硬體 交給硬體的位置 寫入一個 65 之後 0x80000008 記憶體 RAM 第 8 格，從 0 起算 那一格保存 65，日後可以讀出 0x10000000 序列埠 UART 第 0 格 在一般傳送模式下，終端機顯示 A 看第一列。整段記憶體從 0x80000000 開始，收到的號碼比它多 8。因此交給 RAM 的位置是 8。這個相對於起點的距離叫 偏移量 。裝置只需要懂自己的編號，整台電腦的地址分配交給匯流排管理。 第二列的「第 0 格」有特別用途，寫入會送出一個字元，讀取則可能拿走一個剛收到的字元。同樣使用 CPU 的讀寫指令，卻讓裝置執行動作，這種接法稱為 記憶體映射輸入輸出 ，簡寫 MMIO。 還要告訴匯流排一次要幾格。假設某個區域只剩最後兩格，一次寫四格就會超出去。即使隔壁剛好也有裝置，本機也會拒絕整筆交易。在下方算例試試看，把位址設成 0x87ffffff ，模式選 Firmware，將寬度從 1 改到 2，觀察哪個條件先失敗。"
 ],
 [
  "book/07-bus.html#trace",
  "07  實體匯流排、RAM 與 ROM",
  "互動圖解",
  "整機接線，從按下 A 到螢幕回送 假設核心已開啟輸入中斷，並安排好位址對應。跟著同一個 A 走。灰線是本例用到的連接，箭頭是這一步的方向。"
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
  "book/08-sv39.html#intro1",
  "08  Sv39 三層頁表與缺頁",
  "為什麼同一個號碼可以讀到不同的值？",
  "假設程式甲與乙各有一份筆記，兩份筆記都從第 0 頁編號。甲讀第 3 頁第 2 格，乙也讀第 3 頁第 2 格。只知道這兩個數字，還少了一項資料， 現在讀的是誰的筆記？ 作業系統把記憶體切成固定大小的區塊，叫「頁」。為了方便手算，先假設每頁只有十格。以下是核心替兩個程式各自準備的對照表，也叫 頁表 。 正在執行的程式 程式眼中的頁號 真正放資料的頁號 允許的動作 甲 3 8 讀、寫 乙 3 5 只讀 兩個程式都提出位址 32。用 32 除以 10，商是 3，餘數是 2。拿頁號 3 去查表， 頁內的距離 2 保留不變 。甲會讀到 8 × 10 + 2 = 82 這格，乙會讀到 5 × 10 + 2 = 52 這格。若乙要求寫入，即使找到了 52，也會因為只有讀取權限而失敗。 32 是程式看見的虛擬位址，82 或 52 是硬體實際要用的實體位址。負責查表、檢查權限、組出最終位址的硬體叫記憶體管理單元（MMU）。核心切換工作時，可以改變 MMU 從哪一張表開始查。兩個程式也可以被刻意安排共用同一個實體頁。"
 ],
 [
  "book/08-sv39.html#intro2",
  "08  Sv39 三層頁表與缺頁",
  "一張表就能說明，為什麼還要三層？",
  "真正的 Sv39 用 39 個位元表示有效的位址資訊，最小一頁是 4096 格。把 4096 寫成 2 的次方是 2¹²，所以最低 12 位剛好能記錄頁內距離，剩下 27 位用來挑頁。假如一次替所有頁都留一筆 8 bytes 的紀錄，一個地址空間就得先用掉 2²⁷ × 8 bytes，也就是 1 GiB。這台虛擬電腦的 RAM 總共才 128 MiB。 解法是 只為用得到的範圍建立下一張表 。第一層先選大區域，第二層再縮小範圍，第三層指出資料頁。一筆紀錄叫頁表項（PTE）。若某項已經指向真正的資料區，查找就在這裡結束，稱為「葉節點」。能在較早一層結束時，一個項目就涵蓋更大的頁。 取得第一張表的位置 查第一層 查第二層 查第三層 保留頁內距離 讀取真正的資料 這張圖畫最長的正常查找路徑。每查一層，MMU 都要真的從 RAM 讀出一筆紀錄。最後一步才是程式原先要求的讀取。下方的 satp 就是 CPU 用來記錄「要不要翻譯、從哪張表開始」的設定。"
 ],
 [
  "book/08-sv39.html#trace",
  "08  Sv39 三層頁表與缺頁",
  "互動圖解",
  "跟著位址走過三層頁表 圖中三張表和資料都放在 RAM 裡。箭頭省略匯流排，分開畫出每一趟查表。數字沿用本章算例。"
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
  "假設 satp=0x8000000000081000 ，根表位於 0x81000000 。VA 選 0x0000000040203120 ，三個索引依序為 1、1、3，頁內位移 0x120。假設頁表內容如下。 層 PTE 的實體地址 條目解讀 L2 0x81000000 + 1 × 8 = 0x81000008 V=1，下一張表在 0x81001000 L1 0x81001000 + 1 × 8 = 0x81001008 V=1，下一張表在 0x81002000 L0 0x81002000 + 3 × 8 = 0x81002018 PPN=0x82000，V/R/W/U=1 最後一列為什麼能得到 0x82000120 ？實體頁號（PPN）是 0x82000 。先乘每頁大小 4096，十六進位的寫法就是在右邊補三個零，得到 0x82000000 。再把原本保留的頁內距離 0x120 加回去，就得到資料真正的位置。 L0 條目的初值為 (0x82000 << 10) | 0x17 = 0x20800017 。U 讀取會把 A 位置一，條目變成 0x20800057 。之後 U 寫入設 D，變成 0x208000d7 。最終資料地址為 0x82000120 。一次資料讀取可能先需要三次頁表讀取與一次 A 位更新。"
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
  "book/09-pmp.html#intro1",
  "09  PMP 與實體記憶體保護",
  "查到位址之後，還要問誰？",
  "韌體是電腦啟動初期執行的程式。這台電腦使用的韌體叫 OpenSBI。交棒給作業系統以後，核心有時還會請它設定計時器。所以放置韌體的那一段 RAM 仍然要保留。 假設核心的頁表把某一頁標成「可以寫」，但對應到的實體位置剛好在韌體保護區。為了看清楚兩次檢查的分工，先假設頁表本身可以正常讀取，韌體已把目標區設為禁止核心寫入。 記憶體管理單元先查頁表。這次找得到頁，頁表也允許寫入。 取得實體位址後，CPU 再依照 實體記憶體保護 （PMP）規則，檢查目前身分能不能寫這一段。 規則拒絕。寫入不會抵達 RAM。核心收到的是實體存取錯誤（Access Fault）。就算一再修改頁表，把它設成可寫，也無法解除這個限制。 反過來，如果第一步就發現頁表只准讀，這次寫入會得到頁面錯誤（Page Fault）。兩次都「寫不進去」，要查的設定卻完全不同。讀下方的規則表時，先找 管哪一段 ，再找 准許做什麼 。R 是讀取、W 是寫入、X 是把內容當指令執行。"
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
  "book/10-uart.html#intro1",
  "10  UART 與終端機",
  "把鍵盤到螢幕的路拆成兩半",
  "先用工作臺的回送範例，這樣不必猜是哪一層幫你顯示打過的字。所謂 回送 ，是程式收到什麼，就照樣送回去。這個實驗有兩個彼此獨立的方向。站在虛擬電腦這一邊，RX 表示收到資料，TX 表示送出資料。 在工作臺輸入 AB 並按 Send。主機把 65、66 送到 UART 的接收區。UART 是通用非同步收發器，實體電腦可以用它把資料依序送過一條線。本機只模擬程式能看見的收發過程，不需要真的接線。接收區依照先來先取的順序排隊，英文叫 FIFO。 動作 接收區剩下什麼 程式得到什麼 TX 面板 送入 AB A、B 尚未讀取 空白 讀一次狀態 A、B 有資料 空白 再讀一次狀態 A、B 仍有資料 空白 讀一次資料 B 65 空白 把 65 寫回傳送位置 B 寫入完成 A 再讀、再寫一次 空 讀到 66 AB 讀狀態就像看隊伍還有沒有人，讀資料才會請排第一個人離開。程式如果不停地問「現在有嗎」，這叫 輪詢 。另一種方法是先告訴 UART 有資料就通知我，等通知來了再取。這就是 第 12 章的外部中斷 。 接著看下面的表時，可以先找三個名字。LSR 是看狀態的地方，RBR 是拿走一個收到的字元，THR 是交出一個要送的字元。後兩者可以用同一個位址，因為 CPU 每次都會說清楚這次是讀還是寫。"
 ],
 [
  "book/10-uart.html#trace",
  "10  UART 與終端機",
  "互動圖解",
  "按下 AB，字元在哪裡排隊？ 工作臺回送範例。圖中把同一顆 UART 的接收區和傳送端分開畫，方便比較兩個方向。"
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
  "book/11-clock.html#intro1",
  "11  虛擬時間、CLINT 與 WFI",
  "暫停執行，誰繼續看時間？",
  "假設你寫了一個小程式，每隔一段時間就要檢查一次工作。一直重複讀時鐘很浪費。處理器有一條叫 WFI 的指令，全名是 Wait For Interrupt，意思是「等中斷來再繼續」。它讓這台虛擬 CPU 暫時不取下一條指令。負責推進時間的 Machine 還在運作。 先用最小的例子。 mtime 是不斷增加的時鐘讀數。 mtimecmp 是預先寫好的響鈴時間。假設讀數已經是 100，響鈴時間設成 103，CPU 正在等待，而且只開了這一種通知。 下一次推進 時鐘讀數 已到 103？ 處理器會看到什麼 第一次 101 還沒 繼續等 第二次 102 還沒 繼續等 第三次 103 到期 計時器請求出現，可以離開等待 若沒有改期限 104 仍然到期 請求仍在，並未自動消失 比較條件是「大於或等於」。如果要在 110 再響一次，就要把期限改成 110。這也解釋了為何不能只把請求當成稍縱即逝的脈衝。 在完整開機模式，負責這個時鐘的裝置叫 CLINT，管理靠近 CPU 的計時器與軟體中斷。它先通知韌體。韌體再讓核心看見自己的計時器通知，核心才決定要不要換工作。下文的 MTIP 是韌體這一層的「時間到了」，STIP 是核心這一層的「時間到了」。 能醒來、能進入處理程式、真的換了工作 ，是三個不同的判斷。"
 ],
 [
  "book/11-clock.html#trace",
  "11  虛擬時間、CLINT 與 WFI",
  "互動圖解",
  "CPU 睡著，誰來叫醒它？ 完整開機模式。假設計時器中斷已開啟，從時間 100 開始，期限設為 103。後半段省略韌體執行所花的時間。"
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
  "book/12-plic.html#intro1",
  "12  PLIC 外部中斷仲裁",
  "通知裡為什麼沒有那個字？",
  "沿用前面的 A。收到字元後，65 還放在 UART 的接收區。UART 同時向外報告「我有資料」。這條請求叫 IRQ。 通知傳遞的是有事要處理，真正的資料留在原裝置。 假設這時磁碟讀取也完成了。負責收集各裝置請求、選出下一個該服務誰的硬體叫 PLIC。選擇順序這件事叫「仲裁」。把下面的例子代入互動算例，就能看到結果。 兩個裝置都啟用，磁碟編號 1、UART 編號 10。它們都提出請求，控制器分別記下一個待處理標記（pending）。 假設磁碟優先序是 2，UART 是 3，通知門檻是 1。3 比較大，也高於門檻，控制器就向 CPU 發出外部中斷通知。 核心收到通知後讀取「領取」欄（claim），得到 10。控制器記下這個要求已有人處理。重讀這一欄可能領到別的要求。 核心知道 10 代表 UART，才去 UART 取出 65。負責跟這個裝置打交道的那段軟體叫 驅動程式 。 驅動處理完，核心將 10 寫回「完成」欄（complete）。這表示本次服務結束。磁碟那筆還在等，後續可以繼續領取。 把門檻改成 3，最高優先序剛好等於門檻。這時控制器不會主動通知 CPU，核心如果自己去讀領取欄，仍然能得到 10。門檻和領取各自控制哪一步，是本章最值得試的地方。"
 ],
 [
  "book/12-plic.html#trace",
  "12  PLIC 外部中斷仲裁",
  "互動圖解",
  "中斷通知帶著字元嗎？ UART 的接收中斷已開啟，優先序高於門檻。實線表示讀寫，虛線表示通知。先猜猜，哪一步 CPU 才會拿到 A？"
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
  "book/13-virtio.html#intro1",
  "13  VirtIO MMIO 與裝置協商",
  "開機程式第一次遇到硬碟",
  "在 Windows 上，你可能看到 boot.img 。在虛擬電腦裡，開機程式看到的卻是一個可以讀寫許多小區塊的裝置。這些區塊叫磁區，編號從 0 開始，每區 512 個位元組。主機上的檔案路徑只有模擬器需要知道。 雙方必須對「你是哪一種裝置」「資料要放在哪裡」「什麼時候算完成」有共同約定。這套給虛擬裝置用的約定叫 VirtIO 。本機透過特定位址讀寫裝置設定，跟第 7 章寫 UART 的方法相同。兩邊能共用同一塊 RAM，所以大批資料可以放在 RAM 裡，只用少量裝置讀寫來傳達位置和進度。 開機程式第一次要讀磁碟，先做四件事。 認出裝置。 讀一個約定好的辨識數字（Magic），再讀版本和裝置種類。空插槽也可能回應前兩項，所以要看到裝置種類為 2，才能確認是區塊裝置。 談好功能。 裝置列出會做的事，驅動選出雙方都會的部分，寫回去，再讀回確認。例如能否要求把暫存的磁碟寫入同步到主機檔案。這一來一回叫功能協商。 交代工作區在哪裡。 驅動先在 RAM 劃出三塊空間，分別放資料位置清單、等著處理的工作和已完成的工作。把它們各自的起點與佇列大小告訴裝置。 宣告準備完成。 這時雙方才知道用哪種格式、去哪裡找請求。即使做到這裡，磁碟第 0 區的資料也還沒讀出來。 下一章會把第一筆工作填進這三塊空間。現在讀表格時，可以先找 DeviceID 、 QueueReady 、 Status ，它們分別回答「你是誰」「放工作的地方準備好了嗎」「雙方談到哪一步了」。"
 ],
 [
  "book/13-virtio.html#trace",
  "13  VirtIO MMIO 與裝置協商",
  "互動圖解",
  "驅動程式怎麼跟磁碟約定工作區？ 以一個有八格的佇列為例。藍色虛線是設定要求，完成協商後還要另外送出讀取工作。"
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
  "book/14-dma.html#intro1",
  "14  Virtqueue、DMA 與磁碟完成",
  "一筆讀取要準備哪三樣東西？",
  "假設要把磁碟第 7 區的內容讀進記憶體。想像你就是驅動程式。你已經知道資料大小是 512 個位元組，先找一塊空的 RAM 準備接收，稱為 緩衝區 。現在還要告訴裝置讀哪裡，並留地方讓它回覆成功或失敗。 在 RAM 留下的東西 誰填內容 這次填什麼 一份 16 位元組的要求 驅動程式 請讀取第 7 區 一塊 512 位元組的空間 磁碟裝置 讀出來的資料 一格結果 磁碟裝置 成功寫 0，其他值代表錯誤或不支援 裝置讀了第一份要求，寫了後兩塊。因此「裝置寫回多少」的答案是 512 + 1 = 513。多出來的一格告訴驅動這筆工作成不成功。它不屬於磁碟的檔案內容。 這三塊記憶體可以相隔很遠。驅動替每一塊再寫一筆說明，記下起點、長度、裝置可不可以寫入，以及下一筆說明放在哪裡。這樣一筆說明叫 描述符 。一串說明只要交出第一筆的編號，裝置就能順著找到其餘兩筆。"
 ],
 [
  "book/14-dma.html#intro2",
  "14  Virtqueue、DMA 與磁碟完成",
  "CPU 怎麼知道工作已經做完？",
  "驅動把第一筆編號放進「待辦清單」，更新已交付的筆數，再寫一次通知暫存器。裝置檢查範圍後，依照說明直接把資料放進指定的 RAM。這種讓裝置直接存取記憶體的方式稱為 DMA。從虛擬 CPU 的角度看，它不用自己執行 512 次逐字元搬運。主機仍然要執行模擬器的檔案讀取和資料複製。 裝置做完就把這次的編號與長度放進「完成清單」，更新完成筆數。兩張清單都只有固定格數，走到最後一格後繞回第一格接著用，所以叫「環」。描述符表加上兩個環，合起來就是一組 virtqueue ，也就是雙方共用的工作佇列。 有兩種方式知道可以收結果。開機時 WUWAOS 的載入程式會自己反覆讀完成筆數，等它改變。若驅動採用中斷，也可以等 第 12 章的 PLIC 通知後再來查。無論何種方式，最後都要核對回來的是哪一筆、寫了多少、結果那一格是否為 0。"
 ],
 [
  "book/14-dma.html#trace",
  "14  Virtqueue、DMA 與磁碟完成",
  "互動圖解",
  "讀 512 格，為什麼寫回 513 格？ 同一塊 RAM 分成待辦、資料和結果三區。放慢觀看一次同步處理，箭頭表示資料方向，沒有模擬磁碟轉速。"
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
  "book/15-elf.html#intro1",
  "15  從 ELF 到第一個字元",
  "先讀說明，再擺放程式",
  "你打開一本書，最前面可能是封面和目錄。目錄說「第一章在第 7 頁」。如果有人請你朗讀第一章，你會先查目錄，再翻到第 7 頁。 本章使用的 hello.elf 也有類似的安排。ELF 是一種約定好的檔案格式，把機器指令、資料和說明放在同一個檔案裡。負責按照說明把各部分放進記憶體的程式叫 載入器 （Loader）。讀這些說明時，特別留意三種位置。 問題 本章範例 誰用這個數字 從檔案的哪裡開始複製第一段？ 從開頭往後數 256 個位元組，也就是 0x100 載入器讀檔案 要把這段放到記憶體的哪裡？ 0x80000000 載入器寫 RAM CPU 從哪裡開始執行？ 0x80000002 CPU 第一次取指令 最後兩個數字只差 2。這是測試故意做的安排。記憶體最前面兩格放了會引發錯誤的指令。只有照著說明設定正確的 入口位址 ，才能跳過它，執行真正的程式。 這個程式直接操作序列埠，沒有作業系統在中間幫忙，稱為「裸機程式」。跑成功後可以看到一句問候。想知道它如何印出字母，回頭看 第 3 章的 AB 迴圈 ，再把兩個字母換成整句話。"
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
  "book/16-direct.html#intro1",
  "16  裝置樹與 Direct Boot",
  "如果只把核心放進 RAM",
  "核心是作業系統裡負責管理記憶體、分配處理器時間、操作裝置的部分。現在假設它的第一條指令已經能執行。它想印出「我啟動了」，至少得知道 這台機器用哪一種輸出裝置、送資料要寫到哪裡 。 如果把所有位址都寫死在核心裡，換一台配置不同的機器就可能出錯。一種常見的做法是讓開機環境整理一份硬體說明。這份說明像一棵樹。根代表整台機器，下一層列出處理器、記憶體、序列埠等項目，每項下面再列細節，這就是 裝置樹 。 想像你在序列埠項目讀到以下資料。這是為了閱讀方便而翻成中文的示意。 序列埠 種類 ns16550a 起始位址 0x10000000 負責通知誰 中斷控制器 2 裝置編號 10 第一行幫忙選擇懂這種硬體的驅動程式。第二行讓驅動知道往哪裡送字。後兩行則告訴核心，哪一個控制器回報了哪個編號時，應該回來找這個驅動程式。這份說明本身不會傳送任何字元，真正處理讀寫的仍是 第 10 章的 UART 。 為了讓核心找得到這份說明，開機環境把樹整理成一串能放進記憶體的資料。這種攤平的格式叫 FDT，存下來的那一整塊資料常稱為 DTB。開機時用暫存器 a1 把它的 起始位址 交給核心，這樣一個暫存器就能指向整份清單。 本章用 Direct（直接啟動）來看這件事。模擬器先放好核心、填好開機資訊，就讓核心開始工作。若核心需要向更高權限請求服務，雙方遵守的呼叫約定叫 SBI。本模式由模擬器提供少數服務，下一章改由實際執行的 OpenSBI 韌體接手。"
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
  "book/17-firmware.html#intro1",
  "17  從 Reset ROM 到 WUWAOS",
  "先把三個檔案分清楚",
  "假設你已經準備好下面三份檔案。你在主機上執行的 wuwacp.exe 負責模擬電腦，WUWAOS 則要在這台電腦裡自己完成開機。你可以先把「映像」理解成把一塊儲存裝置裡的內容，按順序存成主機上的一個檔案。 主機上的檔案 虛擬電腦拿它做什麼 由誰使用 fw.bin 把開機早期的程式放進記憶體 CPU 會執行裡面的 OpenSBI 韌體，準備底層環境 boot-flash.img 當作一塊開機時就能讀的唯讀儲存裝置，叫 Flash CPU 在這裡執行 Bootloader，負責找出並載入核心 boot.img 當作一顆可以讀寫的磁碟 Bootloader 讀出核心，之後 WUWAOS 也會從這裡讀寫檔案 你可能會問，既然第三個檔案裡已經有作業系統，為什麼還要前兩個？因為剛開機時，CPU 只知道從指定的記憶體位置拿指令。磁碟卻要先收到「讀第幾區、放到哪裡」的請求，裡面的資料才能送進記憶體。 得先有一段不靠這顆磁碟就能執行的程式，替我們完成第一次讀取。 本書使用的是事先做好、已放入核心的磁碟。製作磁碟只要做一次。以後開機可以沿用同一份可寫映像。若每次都換回最初那份，後來存進去的檔案當然也不在裡面。"
 ],
 [
  "book/17-firmware.html#intro2",
  "17  從 Reset ROM 到 WUWAOS",
  "從通電到能打指令，分成五站",
  "第一站，CPU 從哪裡開始？ 模擬器把「下一條指令在哪裡」這個數字設成 0x1000 。這裡有一小段只能讀取的記憶體，叫 Reset ROM。WUWACP 已經替它放好六條指令。它們準備好機器編號、硬體說明的位置和下一站資訊，再跳到 OpenSBI。這裡的「跳」就是改變接下來要讀指令的位置。 第二站，誰準備硬體？ OpenSBI 是一段在最高權限執行的韌體。它讀取硬體說明，設定哪些記憶體能讓下層使用、發生中斷時由誰處理。看到 OpenSBI 的字樣，表示這段程式已經有能力送出文字。此刻還不能推斷磁碟能用。 第三站，誰知道檔名？ OpenSBI 把控制權交給 Flash 裡的 Bootloader。畫面出現 WUWAOS firmware loader 。這段程式懂得操作本機的虛擬硬碟，也懂 WUWAOS 如何在磁碟上組織目錄與檔案。這套組織方式叫 WUFS，也就是 WUWAOS 的檔案系統。 第四站，誰把核心放進去？ Bootloader 讀出 /boot/kernel.elf ，按照檔案裡的說明，把程式和資料分別放到指定的記憶體位置。核心是作業系統裡管理硬體和程式的部分。看到 boot: entering kernel 時，載入程式即將把下一條指令的位置改成核心的入口。 第五站，誰在等你打字？ 核心開始管理記憶體、接手裝置，把磁碟上的檔案系統接到能使用的目錄下，這叫「掛載」。最後看到 wuwaos/> ，就能輸入命令。負責解讀你打的命令並執行它的程式叫 Shell。試著輸入 ls ，它列出的是虛擬電腦裡的目錄內容。 六條起始指令 韌體準備硬體 載入程式找檔案 核心接管電腦 Shell 等你輸入"
 ],
 [
  "book/17-firmware.html#intro3",
  "17  從 Reset ROM 到 WUWAOS",
  "再慢看一次，怎麼從一堆數字找到檔案？",
  "磁碟只接受一小區一小區的讀寫，每區有 512 個位元組。從第 0 區到某個有名字的檔案之間，還差幾個步驟。以下對照 WUWAOS 這一版的開機程式 。 先讀第 0 區。 前八個字元應該是 WUFS0002 或 WUFS0003 。這區還記著磁碟大小、檔案紀錄表的位置和資料從哪裡開始。它像整顆磁碟的總目錄說明，叫 superblock。 檢查第 1 區。 檔案系統修改到一半時可能留下待處理的紀錄，叫日誌。這個載入程式只讀取磁碟，無法幫核心復原資料。若第 1 區有非零內容，它會停下並報告問題。 從最外層目錄開始找。 路徑最前面的 / 代表根目錄。程式先讀編號 0 的檔案紀錄，在根目錄找名叫 boot 的項目，再進到那個目錄找 kernel.elf 。每個項目會帶你找到相應的檔案紀錄，叫 inode。紀錄裡才有檔案大小、資料放在哪裡等資訊。 依照紀錄讀出檔案。 每次讀一區，載入程式都要告訴裝置是哪一區、接收位置在哪裡，等完成後核對資料長度和結果。想看一次實際傳輸，可讀 磁碟讀取的 513 個位元組 。 把檔案變成正在跑的程式。 載入程式檢查檔案格式，逐段放好內容，確認剛寫進去的指令可供 CPU 取用。它重設磁碟的通訊狀態，好讓核心重新接手，最後跳到入口。這次重設不會清空磁碟。 所以看到 boot: /boot/kernel.elf missing 時，已經知道韌體和載入程式都跑起來了，而且程式已通過前面的磁碟格式檢查。這條訊息也可能來自目錄或檔案紀錄讀取失敗。先查磁碟內容，比從 CPU 第一條指令重新猜有用。 到這裡已經能解釋整條開機路徑。想動手試可以去 第 19 章 。接下來把每次交接對應到真正的位址與程式碼。"
 ],
 [
  "book/17-firmware.html#trace",
  "17  從 Reset ROM 到 WUWAOS",
  "互動圖解",
  "從按下 Enter 到 WUWAOS 開機 這是一顆 CPU 先後執行的程式。紫色線表示換下一段程式執行，綠色線表示搬資料。試著換成找不到核心的磁碟。"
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
  "book/18-tools.html#intro1",
  "18  命令列與組語工作臺",
  "兩種輸入文字的地方",
  "你在 Windows 打開 PowerShell，看到的可能是 PS C:\\programing\\WUWACP> 。這時輸入的命令由 Windows 上的 PowerShell 解讀。啟動模擬器後，若看到 wuwaos/> ，接下來的輸入就可以送給虛擬電腦裡的 WUWAOS。兩者可能顯示在同一個視窗裡，處理它們的程式卻不同。 還有一個適合看 CPU 的地方，叫 Workbench（組語工作臺）。它左邊可以寫組語，右邊顯示 CPU 目前記著的數字。這裡不用先安裝作業系統。按照下方「組譯器與執行器的分界」啟動工作臺後，先用下面這段程式練習。 .section .text .globl _start _start: addi a0, zero, 42 addi a0, a0, 1 ebreak 前三行告訴工具這是程式區，執行起點叫 _start 。後三行才是 CPU 要執行的動作。 按 Assemble 。組譯器把文字翻成 CPU 能讀的數字。此時程式已經放進記憶體，第一條加法還沒執行。 按一次 Step ，看 x10，也就是 a0。現在應該是十六進位 0x2a ，換成十進位就是 42。 再按一次 Step ，原來的 42 加 1 變成 0x2b 。比較兩次 PC 前進多少。工具若選用較短的壓縮編碼，這一步可能只前進兩格。 第三次遇到斷點。按 Reset 可以回到剛載入時的狀態，再做一次。 想直接在文字視窗執行整個程式時，用下面的命令列介面（CLI）。表中的大寫檔名要換成自己電腦上的檔案路徑。"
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
  "book/19-lab.html#intro1",
  "19  實驗室︱驗證磁碟開機",
  "第一次操作，先選一條路",
  "電腦上已經有這個專案和開機檔案 ，先做下面的檔案檢查。四列都顯示 True，就能用副本嘗試開機。只使用你信任的檔案。 從 GitHub 剛下載原始碼 ，通常還沒有編譯好的程式和映像。請先照 第 15 章 建置，再看本章「準備相同條件」。網站本身只能閱讀和操作算例，真正的電腦模擬器在你的主機執行。 只想先讀懂畫面 ，直接看下方的開機紀錄，不需要安裝任何東西。 在 Windows 的 WUWACP 專案資料夾開啟 PowerShell。以下用本書實驗時的 build/p7 路徑，若使用「準備相同條件」一節另做的磁碟，請改成 build/book-lab 。 ../WUWAOS 指上一層資料夾裡另一個名叫 WUWAOS 的專案。 Test-Path ./build/release/wuwacp.exe Test-Path ./build/p7/fw.bin Test-Path ../WUWAOS/build/boot-flash.img Test-Path ./build/p7/boot.img True 代表這個位置有東西，還不能保證內容正確。四項依序是模擬器、韌體、開機載入程式和磁碟。先關閉正在使用這份磁碟的模擬器。以下命令會為這一次操作建立獨立副本，並顯示它的位置。 $disk = \"build/p7/session-$([guid]::NewGuid()).img\" Copy-Item build/p7/boot.img $disk -ErrorAction Stop Write-Output $disk ./build/release/wuwacp.exe --firmware --console build/p7/fw.bin --flash ../WUWAOS/build/boot-flash.img --disk $disk --firmware 選擇從韌體開機。 --console 讓你能在終端機打字。 --flash 後面是開機載入程式所在的映像， --disk 後面是這次實際使用的磁碟副本。每次重新執行整段都會建立新副本。要沿用這次的資料，請記下輸出的檔名，下次把最後一行的 $disk 換成那個檔名。"
 ],
 [
  "book/19-lab.html#intro2",
  "19  實驗室︱驗證磁碟開機",
  "怎麼判斷真的開好了？",
  "以下只摘出幾行容易辨認的文字，中間還會有其他訊息。 OpenSBI v1.3 WUWAOS firmware loader boot: entering kernel WUWAOS booting... [fs] Mounted existing WUFS volume wuwaos/> 前三行說明早期程式已經運作，準備交給核心。第四行是核心自己傳來的消息。第五行說核心找到磁碟上原有的檔案系統。等到最後一行再打 echo hello 並按 Enter，看到 hello 和新的提示符，就確認輸入與輸出來回都通了。 可以再試 ls 看有哪些檔案，或輸入 ps 查看正在運作的程式。要離開互動模式，按住 Ctrl 再按右方括號鍵 ] 。這會結束模擬器，請先等寫入工作完成。 第一次看到一大串英文，不必每行都懂。下面是本書驗證時，使用磁碟副本依序執行這三個指令的部分輸出。每次分到的編號和計數可能不同。 畫面出現的文字 它在說什麼 [thread] PID=2 TID=2 Ready -> Running 核心把一個工作從「準備好了」改為「正在執行」。PID 是程式這次執行的編號，TID 是其中一條執行緒的編號。 hello 這才是 echo hello 要印給你的文字。 [exit] PID=2 status=0 剛才的程式已經結束，回報成功。中間即使看到 Zombie，也只表示工作已結束、還在等上層收取結果。 bin/ 、 boot/ 、 dev/ 、 home/ 這是 ls 列出的四個目錄。第 17 章提過的核心檔案就在 boot/ 裡。 1 0 shell Running ps 顯示負責接收命令的 Shell 還在運作。 submitted=43 completed=43 這次觀察時已送出 43 筆磁碟要求，也完成 43 筆。接著還要看 io_errors=0 和 protocol_errors=0 ，確認沒有記錄讀寫或通訊格式錯誤。 接下來的兩組實驗把人眼觀察改成由程式逐條檢查。第二組故意讓核心消失，藉此確認剛才成功開機時，載入程式真的有去磁碟找它。"
 ],
 [
  "book/19-lab.html#s1",
  "19  實驗室︱驗證磁碟開機",
  "準備相同條件",
  "建置是把程式原始碼轉換成可以執行的檔案。Release 是為一般使用而開啟最佳化的版本。先完成 第 15 章的建置步驟 。以下以 Windows PowerShell 配合 Ubuntu WSL 為例。WSL 讓 Windows 可以執行 Linux 工具。 wsl -d Ubuntu 表示請指定的 Ubuntu 環境執行後面的命令。相鄰目錄 ../WUWAOS 使用版本 64b6640 和該專案的工具鏈，在該目錄執行 make build/boot-flash.img build/kernel-disk.elf 。回到 WUWACP，確認 Ubuntu 已安裝含 generic FW_DYNAMIC 的 QEMU。需要自己的韌體與磁碟，本站不提供這些二進位檔。 New-Item -ItemType Directory -Path build/book-lab -ErrorAction Stop wsl -d Ubuntu -- cp /usr/share/qemu/opensbi-riscv64-generic-fw_dynamic.bin build/book-lab/fw.bin python ../WUWAOS/tools/make_disk.py --image build/book-lab/boot.img --kernel ../WUWAOS/build/kernel-disk.elf 使用全新的目錄。若目錄已存在，請換名並同步調整以下路徑。SHA-256 是依照檔案內容算出的一串比對值。PowerShell 的 Get-FileHash build/book-lab/fw.bin 可以算出韌體的比對值。記下各映像 SHA-256，與章末 FIRMWARE.md 的版本紀錄比對。檔案系統寫入後，映像雜湊可能改變。"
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
  "book/20-reference.html#intro1",
  "20  查表篇︱指令、CSR 與例外",
  "先用一句話把各章接起來",
  "「程式要讀一個字，結果等了很久。」單看這句話，可能是指令還沒跑到、位址沒有對應到正確的裝置、裝置尚未收字，或通知已經到了卻沒有人處理。可以順著這四個問題往下追。 我想問的是 先找哪些詞 回哪裡看實例 現在執行到哪裡？ Hart 是執行指令的硬體，PC 指向下一步，暫存器保存手邊的數字 看一次加法 程式要讀哪裡？ MMU 負責查表換算位址，Bus 依照換算結果把要求交給對應硬體 跟著兩筆寫入走 資料到了沒？ UART 收字，FIFO 依抵達順序排隊，LSR 讓程式查看狀態 送入 AB 誰收到通知？ PLIC 在多個裝置中挑出一個，CPU 透過 Trap 切到核心安排好的處理程式 鍵盤和磁碟同時要求服務 讀規格時還有一個小技巧。遇到像 0x10000005 的長數字，先問「它是位址、資料、指令，還是一組開關？」同一串位元可以有不同意義。找到它被誰拿去做什麼，通常比先換算成十進位有用。"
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
