虛擬時間、CLINT 與 WFI
從 10 MHz 的時間基準算出下一個期限，對照 Direct 與 Firmware 兩條中斷路徑，理解等待與搶占的差別。
src/devices/timer.cpp src/devices/clint.cpp src/machine.cpp tests/clint.cpp tests/timer.cpp
## 三個不同的時鐘問題

「電腦過了多久」、「CPU 做完多少指令」和「模擬器跑了幾秒」分別對應 Guest time、retired 和 Host 單調時鐘。本平台約定每個執行槽位前進一個 tick。定義時間基準 10,000,000 Hz，所以每 tick 表示 100 ns 的 Guest 時間。這是功能模型的計時規則，沒有模擬管線停頓或真的每 100 ns 喚醒 Host。

假設讀到 `time=1,200,000`，想在 50 ms 後收到事件。需要 500,000 ticks，所以傳給 SBI TIME 的絕對期限是 1,700,000。若錯把 500,000 直接寫入比較值，期限早已過去。

## 相同服務，兩種實作

|項目|Direct|Firmware|
|---|---|---|
|時間來源|Timer::tick|Clint::tick，同步 CSR time|
|S 的 ECALL|Direct SBI 記錄 deadline|交由 Guest OpenSBI 在 M 處理|
|比較成立|設定 STIP|硬體設 MTIP，OpenSBI 處理並通知 S|
|下一個期限|更新虛擬 deadline|韌體寫 mtimecmp|

@flow mtime ≥ mtimecmp|MTIP 待處理|M-mode Trap|OpenSBI 處理|STIP 待處理|S-mode 排程器

## CLINT 的三個暫存器

基址 `0x02000000`。它是 Hart 本地的中斷來源，不走 PLIC。單 Hart 版本只有一份比較值及軟體旗標。

|偏移|欄位|作用|
|---|---|---|
|0x0000|msip，32 位|bit 0 控制 mip.MSIP，機器軟體中斷碼 3|
|0x4000|mtimecmp，64 位|無號比較門檻。重置值為全一|
|0xbff8|mtime，64 位|每槽加一，重置為零|

可用完整 64 位操作兩個時間暫存器，也可用低、高 32 位分別讀寫。分兩次寫入會短暫形成新舊各半的數值。若需用兩次以上的窄寫更新比較值，可以先把低半寫成全一，更新高半後再寫最終低半，減少中途誤觸發。

@src src/devices/clint.cpp|void Clint::tick|7

## WFI 何時繼續

WFI 成功執行後，PC 已前進，Hart 進入 waiting。系統模式繼續更新時鐘。局部使能的來源 pending 時可離開等待；是否真的跳入向量還要通過委派與全域中斷規則。U 執行 WFI，或 S 在 TW 設置時執行，本版回報非法指令。

這解釋了為何 WUWAOS 的閒置迴圈可能有大量 `timer_wakes`，而 `timer_irqs` 為零。它可以在全域關閉時醒來，自己檢查期限並取消計時。驗證搶占需讓 U 程式一直運算，直到它真的被中斷並重新排程。

## 自我檢查

`machine_timer_irqs=236` 而 `timer_irqs=6`，能推論另外 230 次中斷遺失嗎？

@answer 不能。前者統計 M 計時器 Trap，後者統計 S 計時器 Trap。閒置喚醒、韌體轉送與 Guest 重新設定期限使兩者不必一對一。還要比對排程器的 time slice expired 紀錄。
