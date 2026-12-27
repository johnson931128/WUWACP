# WUWACP 架構與實作

[線上閱讀](https://johnson931128.github.io/WUWACP/) · 離線可開啟 `docs/index.html`。

GitHub Pages 直接發布 main 的 /docs。更新教材時，從有基準版本歷史的完整 Git checkout 執行以下命令。產生器使用 Python 3.10+、Git 和 markdown-it-py，僅重建書籍需要。模擬器與閱讀網站均無此相依。

```sh
python -m pip install markdown-it-py==4.2.0
python tools/build_book.py
git diff --check
```

每章以兩位數開頭。前三行分別是標題、摘要、以空白分隔的版本庫檔案路徑。正文從第二級 Markdown 標題開始。獨立一行的指令如下。

- 每章以一行 `@deeper` 分開白話導讀與深入規格，兩邊都從二級標題開始。產生器會加入繼續閱讀連結。導讀使用 intro1、intro2 等錨點，既有規格的 s1、s2 連結保持不變。
- `@map` 嵌入可點選的硬體圖。
- `@flow 一|二|三` 建立流程圖。
- `@src 路徑|唯一定位字串|行數` 從固定版本擷取程式碼並連到 GitHub。
- `@widget addi` 嵌入算例。其餘名稱為 bus、sv39、plic。
- `@answer 解答` 建立可展開的解答。
- 附錄使用 `@opcodes`、`@csrs`、`@exceptions` 與 `@files` 產生索引。

版面和教學模型直接維護於 `docs/assets/book.css` 和 `docs/assets/book.js`。首頁、章節 HTML 和 search.js 由產生器寫入。章節更名時一併清理對應的舊 HTML。升級規格基準時需更換 REV、重新核對章節與算例、重跑相關實驗，並確認附錄中的名稱和行號。提交前在桌機和手機寬度檢查首頁、章節、搜尋、表格、圖片與互動題。
