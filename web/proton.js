/* Live display of real PROTON VGA (text 0xB8000 or Mode 13h 0xA0000). */
(() => {
  const COLS = 80, ROWS = 25, CW = 9, CH = 16;
  const canvas = document.getElementById("vga");
  const hint = document.getElementById("hint");
  const ctx = canvas.getContext("2d");

  const TEXT_PAL = [
    "#000000", "#0000aa", "#00aa00", "#00aaaa",
    "#aa0000", "#aa00aa", "#aa5500", "#aaaaaa",
    "#555555", "#5555ff", "#55ff55", "#55ffff",
    "#ff5555", "#ff55ff", "#ffff55", "#ffffff",
  ];

  function setSize(w, h) {
    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
    }
  }

  function drawText(cells, attrHex) {
    setSize(COLS * CW, ROWS * CH);
    ctx.fillStyle = "#000";
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    ctx.font = "14px 'IBM Plex Mono', ui-monospace, monospace";
    ctx.textBaseline = "top";
    const attrs = [];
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
        ctx.fillStyle = TEXT_PAL[bg];
        ctx.fillRect(x * CW, y * CH, CW, CH);
        const ch = (cells && cells[i]) || " ";
        if (ch !== " ") {
          ctx.fillStyle = TEXT_PAL[fg];
          ctx.fillText(ch, x * CW, y * CH + 1);
        }
      }
    }
  }

  function b64ToBytes(b64) {
    const bin = atob(b64);
    const out = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
    return out;
  }

  function drawGfx(j) {
    const w = j.w || 320, h = j.h || 200;
    setSize(w, h);
    const pix = b64ToBytes(j.pixels);
    const pal = b64ToBytes(j.pal);
    const img = ctx.createImageData(w, h);
    for (let i = 0; i < w * h; i++) {
      const c = pix[i] || 0;
      img.data[i * 4 + 0] = pal[c * 3 + 0] || 0;
      img.data[i * 4 + 1] = pal[c * 3 + 1] || 0;
      img.data[i * 4 + 2] = pal[c * 3 + 2] || 0;
      img.data[i * 4 + 3] = 255;
    }
    ctx.putImageData(img, 0, 0);
  }

  async function tick() {
    try {
      const r = await fetch("/api/vga", { cache: "no-store" });
      const j = await r.json();
      if (!j.ready) return;
      if (j.mode === 13) {
        drawGfx(j);
        canvas.style.cursor = "none";
      } else {
        drawText(j.cells, j.attr);
        canvas.style.cursor = "text";
      }
      const eip = j.eip != null ? "0x" + Number(j.eip).toString(16) : "";
      hint.textContent = (j.status || "") + "  " + eip;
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

  function canvasPos(e) {
    const r = canvas.getBoundingClientRect();
    const x = Math.floor((e.clientX - r.left) * (canvas.width / r.width));
    const y = Math.floor((e.clientY - r.top) * (canvas.height / r.height));
    return { x, y };
  }

  let lastMouse = { x: -1, y: -1, buttons: -1 };

  async function sendMouse(e, extraBtn) {
    if (canvas.width !== 320) return;
    const p = canvasPos(e);
    const buttons = extraBtn != null ? extraBtn : (e.buttons & 7);
    if (p.x === lastMouse.x && p.y === lastMouse.y && buttons === lastMouse.buttons) return;
    lastMouse = { x: p.x, y: p.y, buttons };
    await fetch("/api/mouse", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ x: p.x, y: p.y, buttons }),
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
  const guiBtn = document.getElementById("btn-gui");
  if (guiBtn) {
    guiBtn.onclick = async () => {
      await fetch("/api/type", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ text: "gui\n" }),
      });
      canvas.focus();
    };
  }
  document.getElementById("btn-focus").onclick = () => canvas.focus();
  canvas.addEventListener("keydown", sendKey);
  canvas.addEventListener("contextmenu", (e) => e.preventDefault());
  canvas.addEventListener("pointerdown", (e) => {
    e.preventDefault();
    canvas.focus();
    try { canvas.setPointerCapture(e.pointerId); } catch (_) {}
    sendMouse(e, e.buttons & 7);
  });
  canvas.addEventListener("pointerup", (e) => sendMouse(e, e.buttons & 7));
  canvas.addEventListener("pointermove", (e) => sendMouse(e));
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
