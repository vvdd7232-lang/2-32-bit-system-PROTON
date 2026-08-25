/* Live display of real PROTON VGA RAM (0xB8000) from the x86 emulator. */
(() => {
  const COLS = 80, ROWS = 25, CW = 9, CH = 16;
  const canvas = document.getElementById("vga");
  const hint = document.getElementById("hint");
  const ctx = canvas.getContext("2d");
  canvas.width = COLS * CW;
  canvas.height = ROWS * CH;

  const PAL = [
    "#000000", "#0000aa", "#00aa00", "#00aaaa",
    "#aa0000", "#aa00aa", "#aa5500", "#aaaaaa",
    "#555555", "#5555ff", "#55ff55", "#55ffff",
    "#ff5555", "#ff55ff", "#ffff55", "#ffffff",
  ];

  function draw(cells, attrHex) {
    ctx.fillStyle = "#000";
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    ctx.font = "14px 'IBM Plex Mono', ui-monospace, monospace";
    ctx.textBaseline = "top";
    let attrs = [];
    if (attrHex && attrHex.length >= COLS * ROWS * 2) {
      for (let i = 0; i < COLS * ROWS; i++) {
        attrs.push(parseInt(attrHex.substr(i * 2, 2), 16));
      }
    }
    for (let y = 0; y < ROWS; y++) {
      for (let x = 0; x < COLS; x++) {
        const i = y * COLS + x;
        const a = attrs[i] || 0x07;
        const fg = a & 0x0f, bg = (a >> 4) & 0x0f;
        ctx.fillStyle = PAL[bg];
        ctx.fillRect(x * CW, y * CH, CW, CH);
        const ch = (cells && cells[i]) || " ";
        if (ch !== " ") {
          ctx.fillStyle = PAL[fg];
          ctx.fillText(ch, x * CW, y * CH + 1);
        }
      }
    }
  }

  async function tick() {
    try {
      const r = await fetch("/api/vga", { cache: "no-store" });
      const j = await r.json();
      if (j.ready) {
        draw(j.cells, j.attr);
        const eip = j.eip != null ? "0x" + Number(j.eip).toString(16) : "";
        hint.textContent = (j.status || "") + "  " + eip;
      }
    } catch (e) {
      hint.textContent = "нет связи с эмулятором";
    }
  }

  async function sendKey(e) {
    if (["ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", " ", "F1", "Tab"].includes(e.key)) {
      e.preventDefault();
    }
    await fetch("/api/key", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ code: e.code, key: e.key, shift: e.shiftKey }),
    });
  }

  document.getElementById("btn-reset").onclick = async () => {
    await fetch("/api/reset", { method: "POST" });
    canvas.focus();
  };
  const bootBtn = document.getElementById("btn-boot");
  if (bootBtn) {
    bootBtn.onclick = async () => {
      await fetch("/api/key", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ code: "Enter", key: "Enter", shift: false }),
      });
      canvas.focus();
    };
  }
  document.getElementById("btn-focus").onclick = () => canvas.focus();
  canvas.addEventListener("keydown", sendKey);
  canvas.addEventListener("click", () => canvas.focus());
  window.addEventListener("keydown", (e) => {
    if (document.activeElement !== canvas) {
      canvas.focus();
      sendKey(e);
    }
  });

  setInterval(tick, 50);
  tick();
  canvas.focus();
})();
