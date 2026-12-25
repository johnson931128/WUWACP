命令列與組語工作臺
從一行組語到可觀察的機器快照。選擇合適的前端，理解輸入時機、執行上限與停止原因。
src/main.cpp src/workbench/main.cpp workbench/toolchain.py workbench/workbench.ld workbench/app.py tests/workbench_runner_test.py
## 先選擇入口

|入口|第一個程式|預設預算|適合的問題|
|---|---|---|---|
|wuwacp PROGRAM.elf|裸機 ELF|100 萬槽|UART 和斷點是否正常|
|wuwacp --direct KERNEL.elf|S-mode 核心|1 億槽|略過韌體後核心能否初始化|
|wuwacp --firmware FW.bin|Reset ROM|2 億槽|韌體與磁碟交接是否正常|
|wuwacp_workbench IMAGE.bin|平坦機器碼|由命令決定|哪一條指令改了暫存器|

CLI 的 ELF 檔上限是 16 MiB。兩種系統模式可以在模式選項之後、檔名前加 `--console`。此時預設無限執行，Ctrl+] 離開。若另給 `--max-steps N`，仍以正整數 N 作為執行上限。Direct 可加 `--disk IMAGE`，Firmware 必須同時提供 `--flash IMAGE --disk IMAGE`。請為每個執行中的模擬器準備獨立可寫磁碟副本。

## 輸入和輸出的時間線

`--rx TEXT` 用於可重複的測試。Bare 一次排入整串，受 16 bytes FIFO 容量限制。系統模式分批補入，CLI 每批最多執行 4096 槽。Firmware 的預排輸入會等到觀察到 CPU 離開 M-mode。若正在測試提示符和人機互動，仍應逐次等待 Guest 回應。

@src src/main.cpp|if (!rx_ready|11

stdout 是 UART，stderr 包含 retired、PC 與停止原因。離開碼 0 可表示裸機斷點或使用者退出，1 是其他裸機 Trap，2 是參數、映像或執行環境錯誤，3 是執行預算耗盡。若 Guest 已進入 shell 並等待輸入，3 也可能是預期結果。

## 組譯器與執行器的分界

桌面介面需要 Python 3.10 以上、Tkinter 和 GNU RISC-V binutils。組譯工具會在 Host 執行，只開啟可信任的組語檔。Linux 可使用 binutils-riscv64-linux-gnu。若安裝在其他路徑，透過 `--tool-prefix` 指定含末尾連字號的完整前綴。

```sh
cmake --build build/release --target wuwacp_workbench
python -m workbench.app --runner build/release/wuwacp_workbench
```

@flow 組語與標籤|as 物件檔|ld 指派地址|objcopy 平坦映像|Runner 快照|Tk 顯示

連結腳本把程式放在 `0x80000000`。objdump 提供指令與原始行對照。Runner 載入 2 bytes 至 960 KiB 的映像，設定 sp 為 `0x80100000`，留下頂部 64 KiB 給堆疊。這是配置慣例，執行中的程式仍可能把堆疊寫壞。

![Workbench 編輯區、暫存器和執行控制](../assets/wuwacp-workbench.png)

## 實驗一筆輸入的生命週期

1. 打開 [雙字元回送範例](https://github.com/johnson931128/WUWACP/blob/57f5cf6/workbench/examples/uart_echo.s)，按 Assemble。先觀察 PC 和 sp。
2. 在 UART RX 送出 BC。逐次 Step，分辨讀 LSR 與讀 RBR 的差異。前者查狀態，後者才消耗資料。
3. 按 Run，每次最多執行 100000 條。核對 UART TX 的 BC 和斷點。再按 Reset，檢查載入時的 RAM 與暫存器。改過來源需重新組譯。

若直接啟動 Runner，啟動時先取得 JSON 快照。`step`、`run N`、`reset` 控制執行，`rx 4243` 排入 B 與 C，`memory 80000000` 讀取 16 bytes RAM，`quit` 結束。快照讓前端能比較 PC、暫存器和 UART 輸出，無須自己實作指令。

## 自我檢查

為什麼 `memory 10000000` 不適合用來觀察上一筆傳送字元？

@answer memory 只讀 RAM。UART 偏移 0 的讀取還會取走 RX 資料，與先前寫入的 TX 無關。應從 TX 面板或快照的 UART 記錄觀察。
