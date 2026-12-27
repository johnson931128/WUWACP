"use strict";
const $ = sel => document.querySelector(sel);
const dialog = $("dialog");
const field = $("dialog input");
function search() {
  const query = field.value.trim().toLowerCase();
  const results = $("#results");
  results.replaceChildren();
  const matches = handbook.filter(([, title, heading, body]) =>
    (title + heading + body).toLowerCase().includes(query));
  if (!matches.length) results.textContent = "查無結果，請試試其他關鍵字。";
  for (const [path, title, heading, body] of matches) {
    const item = document.createElement("a");
    item.href = document.body.dataset.base + path;
    item.textContent = title + "  /  " + heading;
    const snippet = document.createElement("small");
    const start = Math.max(0, body.toLowerCase().indexOf(query) - 28);
    snippet.textContent = (start ? "…" : "") + body.slice(start, start + 95);
    item.append(snippet);
    item.onclick = () => dialog.close();
    results.append(item);
  }
}
field.oninput = search;
$("#find").onclick = () => { search(); dialog.showModal(); field.select(); };
const menu = $("#menu");
function toggleMenu(open) {
  $("aside").classList.toggle("open", open);
  menu.setAttribute("aria-expanded", open);
}
if (menu) {
  const active = $("aside [aria-current]");
  $("aside").scrollTop = active.offsetTop - $("aside").clientHeight / 2;
  menu.onclick = () => toggleMenu(!$("aside").classList.contains("open"));
  $("main").addEventListener("click", () => toggleMenu(false));
  const sections = [...document.querySelectorAll("article h2, article .trace")];
  function highlight() {
    const current = sections.filter(h => h.getBoundingClientRect().top < 140).pop() || sections[0];
    document.querySelectorAll(".toc a").forEach(a => a.classList.toggle("active", a.hash === "#" + current.id));
  }
  window.addEventListener("scroll", highlight, {passive:true});
  highlight();
}
document.addEventListener("keydown", e => {
  if (e.key === "Escape" && menu) toggleMenu(false);
  if (e.key === "/" && !dialog.open && !e.ctrlKey && !e.metaKey && !e.altKey &&
      !e.target.matches("input, select, textarea")) {
    e.preventDefault();
    $("#find").click();
  }
});
document.querySelectorAll("pre").forEach(pre => {
  if (!pre.closest(".source")) {
    const box = document.createElement("div");
    box.className = "listing";
    const caption = document.createElement("span");
    caption.textContent = pre.firstChild.className.replace("language-", "") || "CODE";
    pre.replaceWith(box);
    box.append(caption, pre);
  }
  const copy = document.createElement("button");
  copy.className = "copy";
  copy.textContent = "複製";
  pre.parentElement.prepend(copy);
  copy.onclick = async () => {
    try {
      await navigator.clipboard.writeText(pre.textContent);
      copy.textContent = "已複製";
    } catch {
      window.getSelection().selectAllChildren(pre);
      copy.textContent = "請手動複製";
    }
    setTimeout(() => copy.textContent = "複製", 2000);
  };
});

const hex = (n, width = 1) => "0x" + n.toString(16).padStart(width, "0");
function address(value) {
  if (!/^(0x)?[\da-f]{1,16}$/i.test(value.trim())) throw Error("請輸入最多 16 位十六進位數字");
  return BigInt("0x" + value.trim().replace(/^0x/i, ""));
}
function route(mode, value, width) {
  const a = address(value);
  const regions = [[0x10000000, 256, "UART"], [0x80000000, mode ? 128*1048576 : 1048576, "RAM"]];
  if (mode) regions.push([0xc000000, 0x400000, "PLIC"], [0x10001000, 4096, "VirtIO Block"]);
  if (mode === 2) regions.push([4096, 4096, "ROM"], [0x2000000, 65536, "CLINT"],
    [0x10002000, 7*4096, "VirtIO 空槽"], [0x20000000, 32*1048576, "Flash"]);
  for (const [base, size, name] of regions) {
    const offset = a - BigInt(base);
    if (offset < 0n || offset >= size) continue;
    if (offset > size - width) return "AccessFault（跨出區域）";
    let note = "已路由，暫存器規則另查各章";
    if (offset % BigInt(width)) note = "未自然對齊";
    if ((name === "UART" && width !== 1) ||
        ((name === "PLIC" || name.startsWith("VirtIO")) && width !== 4) ||
        (name === "CLINT" && width !== 4 && !(width === 8 && [0x4000n,0xbff8n].includes(offset))))
      note = "端點不接受此寬度";
    return name + " + " + hex(offset) + "\n" + note;
  }
  return "AccessFault（未映射）";
}

const models = {
  bus: ["Bus 資料讀取（系統模式已掛磁碟）",
    [["模式", ["Bare","Direct","Firmware"], 2], ["PA（十六進位）","0x10000005"], ["Bytes",[1,2,4,8],0]],
    (mode, a, w) => route(mode, a, 1 << w)],
  sv39: ["Sv39 位址拆解", [["VA（十六進位）","0x40203120"]], value => {
    const a = address(value);
    if (BigInt.asUintN(64, BigInt.asIntN(39, a)) !== a) return "非正規位址 → Page Fault";
    return [2,1,0].map(i => "VPN[" + i + "] = " + ((a >> BigInt(12 + 9*i)) & 511n)).join("   ")
      + "\nOffset = " + hex(a & 4095n, 3);
  }],
  addi: ["ADDI 編碼與寫回", [["rd",10,0,31],["rs1",0,0,31],["rs1 值（十六進位）","0x0"],["立即數",42,-2048,2047]],
    (rd, rs, value, imm) => {
      const sum = BigInt.asUintN(64, (rs ? address(value) : 0n) + BigInt(imm));
      const word = ((imm << 20) | (rs << 15) | (rd << 7) | 19) >>> 0;
      return "addi x" + rd + ", x" + rs + ", " + imm + "  →  " + hex(word,8) +
        "\nx" + rd + " = " + hex(rd ? sum : 0n,16) + (rs ? "" : "（來源 x0 固定為零）");
    }],
  plic: ["PLIC 仲裁（兩來源均 pending）",
    [["磁碟優先序",3,0,7],["ID 1",["停用","啟用"],1],["UART 優先序",3,0,7],
     ["ID 10",["停用","啟用"],1],["門檻",3,0,7]], (disk, en1, uart, en10, threshold) => {
      const priority = Math.max(disk * en1, uart * en10);
      return "claim = " + (!priority ? 0 : priority === disk * en1 ? 1 : 10) +
        "   /   通知 = " + (priority > threshold ? "有" : "無");
    }]
};
document.querySelectorAll(".widget").forEach(box => {
  const [name, fields, evaluate] = models[box.dataset.kind];
  box.hidden = false;
  const title = document.createElement("b");
  title.textContent = "教學模型 ／ " + name;
  box.append(title, document.createElement("br"));
  const inputs = fields.map(([text, initial, min, max]) => {
    const label = document.createElement("label");
    label.textContent = text;
    const select = Array.isArray(initial);
    const input = document.createElement(select ? "select" : "input");
    if (select) {
      initial.forEach(v => input.add(new Option(v)));
      input.selectedIndex = min;
    } else {
      if (typeof initial === "number") {
        input.type = "number";
        input.min = min;
        input.max = max;
        input.required = true;
      }
      input.value = initial;
    }
    label.append(input);
    box.append(label);
    return input;
  });
  const output = document.createElement("output");
  box.append(output);
  box.oninput = () => {
    try {
      output.textContent = evaluate(...inputs.map(x => {
        if (!x.validity.valid) throw Error("請輸入 " + x.min + " 到 " + x.max + " 的整數");
        if (x.tagName === "SELECT") return x.selectedIndex;
        return x.type === "number" ? x.valueAsNumber : x.value;
      }));
    } catch (error) { output.textContent = error.message; }
  };
  box.oninput();
});
