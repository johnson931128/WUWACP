// The frames are authored teaching examples. No guest code runs in this player.
(() => {
  const box = document.querySelector(".trace");
  const scene = JSON.parse(box.dataset.trace);
  const reduce = matchMedia("(prefers-reduced-motion: reduce)");
  const player = document.createElement("div");
  player.className = "player";
  player.innerHTML = `
    <div class="variants" role="group" aria-label="切換條件"></div>
    <div class="board">
      <svg viewBox="0 0 600 246" role="img" aria-label="資料路徑">
        <defs>
          <marker id="tip" markerWidth="14" markerHeight="14" refX="12" refY="7"
                  markerUnits="userSpaceOnUse" orient="auto">
            <polygon points="0,0 14,7 0,14" />
          </marker>
        </defs>
        <g class="wires"></g>
        <path class="signal" marker-end="url(#tip)"/>
        <circle class="packet" r="7"/>
        <g class="parts"></g>
      </svg>
      <div class="route"></div>
    </div>
    <div class="controls">
      <button class="play">▶ 播放</button>
      <button class="prev">上一步</button>
      <button class="next">下一步</button>
      <button class="reset">重來</button>
      <select aria-label="播放速度"><option value="9">慢速</option><option selected value="6">正常</option><option value="3">快速</option></select>
    </div>
    <div class="scrub"><input type="range" min="0" value="0" aria-label="選擇步驟"><span></span></div>
    <div class="narration" aria-live="polite" aria-atomic="true"><strong></strong><p></p></div>
    <small>教學示意，時間經過放慢與分段處理。方塊中的數字是這一步完成後的狀態。</small>`;
  box.insertBefore(player, box.querySelector("details"));
  const find = selector => player.querySelector(selector);
  const svg = (name, attrs, parent) => {
    const el = document.createElementNS("http://www.w3.org/2000/svg", name);
    for (const [key, val] of Object.entries(attrs)) el.setAttribute(key, val);
    parent.append(el);
    return el;
  };
  const center = i => [90 + 210 * (i % 3), 49 + 148 * Math.floor(i / 3)];
  const rows = Math.ceil(scene.nodes.length / 3);
  find("svg").setAttribute("viewBox", "0 0 600 " + (98 + (rows-1)*148));
  // Stop at the border of the receiving box, including on diagonal routes.
  function wire(a, b) {
    const [x, y] = center(a), [tx, ty] = center(b);
    const dx = tx - x, dy = ty - y;
    const t = 1 / Math.max(Math.abs(dx) / 81, Math.abs(dy) / 41);
    return "M" + (x + t*dx) + " " + (y + t*dy) + "L" + (tx - t*dx) + " " + (ty - t*dy);
  }
  const nodes = scene.nodes.map((node, i) => {
    if (!node) return null;
    const [x,y] = center(i);
    const g = svg("g", {transform:"translate(" + x + " " + y + ")"}, find(".parts"));
    svg("rect", {x:-79,y:-39,width:158,height:78,rx:10},g);
    svg("text", {y:-6},g).textContent = node[0];
    const value = svg("text", {y:23,class:"reading"},g);
    return {g, value};
  });
  const options = Object.keys(scene.paths || {});
  const choice = options.map((label, i) => {
    const button = document.createElement("button");
    button.textContent = label;
    button.onclick = () => load(i);
    find(".variants").append(button);
    return button;
  });
  if (!options.length) find(".variants").hidden = true;

  const colors = {data:"#72e7be", request:"#91cfff", irq:"#ffc47e", control:"#d9baff"};
  const kinds = {data:"資料", request:"要求", irq:"中斷", control:"執行交接"};
  const signal = find(".signal"), packet = find(".packet"), slider = find("input");
  let frames, index, playing = false, finished = false, elapsed = 0, lastTime, raf, length;
  function load(i) {
    choice.forEach((button, j) => button.setAttribute("aria-pressed", i === j));
    frames = scene.start.concat(scene.paths?.[options[i]] || []);
    slider.max = frames.length;
    const lines = find(".wires");
    lines.replaceChildren();
    const visited = new Set();
    for (const [a,b] of frames) {
      const pair = [a,b].sort().join("-");
      if (!visited.has(pair)) svg("path", {d:wire(a,b)}, lines);
      visited.add(pair);
    }
    show(0);
  }
  function controls() {
    find(".prev").disabled = index === 0;
    find(".next").disabled = index === frames.length;
    find(".reset").disabled = index === 0;
    find(".play").textContent = playing ? "Ⅱ 暫停" :
      finished ? "▶ 重播" :
      index && elapsed > 0 ? "▶ 繼續" : "▶ 播放";
    slider.value = index;
    find(".scrub span").textContent = index + " / " + frames.length;
  }
  function show(step, auto = false) {
    cancelAnimationFrame(raf);
    index = step;
    finished = !auto && step === frames.length;
    elapsed = 0;
    playing = auto;
    const [a,b,title,text,,kind="data"] = frames[index-1] ||
      [-1,-1,"先看起點","按「下一步」一次看一個動作。亮起的方塊是這次的起點和終點，箭頭指向接收的一端。"];
    // Rebuild from the initial snapshot so back, seek and branch changes agree.
    const values = scene.nodes.map(node => node?.[1]);
    for (const frame of frames.slice(0,index)) Object.assign(values,frame[4]);
    nodes.forEach((node,i) => {
      if (!node) return;
      node.value.textContent = values[i];
      node.g.setAttribute("class", i===a ? "send" : i===b ? "receive" : "");
    });
    player.style.setProperty("--pulse",colors[kind]);
    const route = index ? kinds[kind] + "　" + scene.nodes[a][0] + " → " + scene.nodes[b][0] : "準備開始　／　亮線表示這一步的方向";
    find(".route").textContent = route;
    find("svg").setAttribute("aria-label",route + "。" + scene.nodes.map((n,i)=>n ? n[0]+" "+values[i] : "").join("。"));
    find(".narration strong").textContent = title;
    find(".narration p").textContent = text;
    signal.style.strokeDasharray = ["irq","request"].includes(kind) ? "8 6" : "";
    signal.style.display = index ? "" : "none";
    if (index) {
      signal.setAttribute("d",wire(a,b));
      length = signal.getTotalLength();
    }
    controls();
    draw();
    lastTime = performance.now();
    if (playing || (index && !reduce.matches)) raf = requestAnimationFrame(tick);
  }
  const duration = () => Number(find("select").value)*1000;
  const travel = 1200;
  function draw() {
    const moving = index && !reduce.matches && elapsed < travel;
    packet.style.display = moving ? "" : "none";
    if (!moving) return;
    const point = signal.getPointAtLength(length * elapsed / travel);
    packet.setAttribute("cx",point.x);
    packet.setAttribute("cy",point.y);
  }
  function tick(now) {
    elapsed += Math.max(0, now - lastTime);
    lastTime = now;
    draw();
    if (playing && elapsed >= duration()) {
      if (index < frames.length) return show(index+1,true);
      playing = false;
      finished = true;
      controls();
      return;
    }
    if (playing || elapsed < travel) raf = requestAnimationFrame(tick);
  }
  function pause() {
    cancelAnimationFrame(raf);
    playing = false;
    controls();
  }
  find(".play").onclick = () => {
    if (playing) return pause();
    if (!index || finished) return show(1,true);
    cancelAnimationFrame(raf);
    playing = true;
    lastTime = performance.now();
    controls();
    raf = requestAnimationFrame(tick);
  };
  find(".prev").onclick = () => show(index-1);
  find(".next").onclick = () => show(index+1);
  find(".reset").onclick = () => show(0);
  slider.oninput = () => show(Number(slider.value));
  document.addEventListener("visibilitychange", () => { if (document.hidden && playing) pause(); });
  load(0);
})();
