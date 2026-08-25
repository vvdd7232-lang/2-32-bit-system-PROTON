/* PROTON live VGA session — GRUB menu then 32-bit kernel shell. */
(() => {
  const COLS = 80, ROWS = 25;
  const CW = 9, CH = 16;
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

  const cells = Array.from({ length: ROWS * COLS }, () => ({ ch: " ", fg: 7, bg: 0 }));
  let cx = 0, cy = 0, fg = 11, bg = 0;
  let cursorOn = true, blink = true;
  let mode = "grub"; // grub | cli | kernel | snake
  let selected = 0;
  let timeout = 5;
  let freeze = false;
  let statusOn = true;

  const entries = [
    "PROTON 32-bit System",
    "PROTON 32-bit System (recovery)",
    "GRUB command line",
    "Reboot",
  ];

  function idx(x, y) { return y * COLS + x; }

  function put(x, y, ch, f = fg, b = bg) {
    if (x < 0 || y < 0 || x >= COLS || y >= ROWS) return;
    cells[idx(x, y)] = { ch: ch || " ", fg: f, bg: b };
  }

  function fill(ch, f, b) {
    for (let i = 0; i < cells.length; i++) cells[i] = { ch, fg: f, bg: b };
  }

  function writes(x, y, s, f = fg, b = bg) {
    for (const c of s) put(x++, y, c, f, b);
  }

  function textRows() { return statusOn ? ROWS - 1 : ROWS; }

  function scroll() {
    const rows = textRows();
    for (let y = 0; y < rows - 1; y++) {
      for (let x = 0; x < COLS; x++) cells[idx(x, y)] = { ...cells[idx(x, y + 1)] };
    }
    for (let x = 0; x < COLS; x++) cells[idx(x, rows - 1)] = { ch: " ", fg, bg };
  }

  function putc(c) {
    if (c === "\n") { cx = 0; cy++; }
    else if (c === "\r") cx = 0;
    else if (c === "\b") {
      if (cx > 0) { cx--; put(cx, cy, " "); }
    } else {
      put(cx, cy, c);
      cx++;
    }
    if (cx >= COLS) { cx = 0; cy++; }
    if (cy >= textRows()) { scroll(); cy = textRows() - 1; }
  }

  function write(s) { for (const c of s) putc(c); }

  function status(left, right) {
    const barFg = 0, barBg = 3;
    for (let x = 0; x < COLS; x++) put(x, ROWS - 1, " ", barFg, barBg);
    writes(1, ROWS - 1, left.slice(0, 50), barFg, barBg);
    const r = right.slice(0, 28);
    writes(COLS - r.length - 1, ROWS - 1, r, barFg, barBg);
  }

  function draw() {
    ctx.fillStyle = "#000";
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    ctx.font = "14px 'IBM Plex Mono', ui-monospace, monospace";
    ctx.textBaseline = "top";
    for (let y = 0; y < ROWS; y++) {
      for (let x = 0; x < COLS; x++) {
        const c = cells[idx(x, y)];
        ctx.fillStyle = PAL[c.bg];
        ctx.fillRect(x * CW, y * CH, CW, CH);
        if (c.ch && c.ch !== " ") {
          ctx.fillStyle = PAL[c.fg];
          ctx.fillText(c.ch, x * CW, y * CH + 1);
        }
      }
    }
    if (cursorOn && blink && (mode === "kernel" || mode === "cli")) {
      ctx.fillStyle = PAL[fg];
      ctx.fillRect(cx * CW, cy * CH + CH - 3, CW - 1, 2);
    }
  }

  function box(x, y, w, h, attrFg = 15, attrBg = 1) {
    const hline = "═", vline = "║";
    const tl = "╔", tr = "╗", bl = "╚", br = "╝";
    put(x, y, tl, attrFg, attrBg);
    put(x + w - 1, y, tr, attrFg, attrBg);
    put(x, y + h - 1, bl, attrFg, attrBg);
    put(x + w - 1, y + h - 1, br, attrFg, attrBg);
    for (let i = 1; i < w - 1; i++) {
      put(x + i, y, hline, attrFg, attrBg);
      put(x + i, y + h - 1, hline, attrFg, attrBg);
    }
    for (let i = 1; i < h - 1; i++) {
      put(x, y + i, vline, attrFg, attrBg);
      put(x + w - 1, y + i, vline, attrFg, attrBg);
      for (let j = 1; j < w - 1; j++) put(x + j, y + i, " ", 15, 1);
    }
  }

  function drawGrub() {
    fill(" ", 15, 1);
    writes(2, 1, "GNU GRUB  version 2.12-PROTON", 14, 1);
    box(2, 3, 76, 12);
    for (let i = 0; i < entries.length; i++) {
      const sel = i === selected;
      const f = sel ? 0 : 15, b = sel ? 7 : 1;
      for (let x = 4; x < 76; x++) put(x, 5 + i, " ", f, b);
      if (sel) put(4, 5 + i, "*", f, b);
      writes(6, 5 + i, entries[i], f, b);
    }
    writes(4, 17, "Use the ^ and v keys to select which entry is highlighted.", 15, 1);
    writes(4, 18, "Press enter to boot the selected OS, `e' to edit the commands", 15, 1);
    writes(4, 19, "before booting or `c' for a command-line.", 15, 1);
    writes(4, 21, `The highlighted entry will be executed automatically in ${timeout}s.`, 14, 1);
    writes(2, 23, "PROTON 32-bit  •  Multiboot  •  i386", 15, 1);
    cursorOn = false;
    hint.textContent = "GRUB menu";
    draw();
  }

  /* -------- GRUB CLI -------- */
  let cliY = 0;
  function startCli() {
    mode = "cli";
    fill(" ", 7, 0);
    fg = 7; bg = 0; cx = 0; cy = 0; cursorOn = true;
    write("GNU GRUB  version 2.12-PROTON\n");
    write("Minimal BASH-like line editing is supported.\n");
    write("Type help. ESC returns to the menu.\n\n");
    cliPrompt();
    hint.textContent = "grub>";
    draw();
  }
  function cliPrompt() {
    fg = 10;
    write("grub> ");
    fg = 7;
    line = "";
    cliY = cy;
  }

  /* -------- Kernel -------- */
  const files = {
    README: "PROTON is a 32-bit protected-mode operating system.\nIt boots through a Multiboot-compliant GNU GRUB loader.\n",
    motd: "Welcome to PROTON 32-bit System.\nBooted by GNU GRUB. Type 'help' in the shell.\n",
    "grub.cfg": "set timeout=5\nset default=0\nmenuentry \"PROTON 32-bit System\" {\n    multiboot /boot/proton.bin\n    boot\n}\n",
    version: "PROTON 1.0.0 (Nucleus)\n",
  };
  const hist = [];
  let histView = -1;
  let line = "";
  let ticks = 0;
  let bootMs = Date.now();
  let userFg = 7;
  const klog = [];
  const fortunes = [
    "A proton never forgets its charge.",
    "32 bits ought to be enough for anybody. — PROTON, 2026",
    "GRUB loads you. You load the world.",
    "Protected mode: because real mode had no boundaries.",
    "There is no cloud. It is just someone else's IDT.",
    "Have you tried turning the PIC off and on again?",
    "In space, nobody can hear your triple fault.",
  ];

  function kprintf(s) { write(s); }

  function bootKernel() {
    mode = "kernel";
    statusOn = true;
    fill(" ", 11, 0);
    fg = 11; bg = 0; cx = 0; cy = 0; cursorOn = true;
    ticks = 0;
    bootMs = Date.now();
    klog.length = 0;
    const log = (s) => { klog.push(s); write(s + "\n"); };

    write("\n");
    write("  ####   ####    ###   #####   ###   #   #\n");
    write("  #   #  #   #  #   #    #    #   #  ##  #\n");
    write("  ####   ####   #   #    #    #   #  # # #\n");
    write("  #      #  #   #   #    #    #   #  #  ##\n");
    write("  #      #   #   ###     #     ###   #   #\n\n");
    fg = 15;
    write("  PROTON 32-bit System  v1.0.0  \"Nucleus\"\n");
    fg = 8;
    write("  Multiboot / GNU GRUB  •  i386 protected mode\n\n");
    fg = 7;
    log("[boot] kernel 0x00100000 .. 0x0011c000  (114688 bytes)");
    fg = 10;
    log("[boot] Multiboot magic OK (0x2BADB002) — loaded by GRUB");
    fg = 7;
    log("[boot] bootloader : GNU GRUB 2.12-PROTON");
    log("[boot] cmdline    : root=/dev/ram0 console=vga");
    log("[boot] mem_lower  : 640 KiB");
    log("[boot] mem_upper  : 31744 KiB");
    log("[boot] loading GDT...");
    log("[boot] GDT  08:code  10:data  (32-bit flat)");
    log("[boot] loading IDT + remapping PIC...");
    log("[boot] PIT 100 Hz, keyboard IRQ1...");
    log("[boot] heap allocator...");
    log("[boot] ramfs...");
    log("[boot] CPU vendor GenuineIntel");
    log("[boot] interrupts on");
    fg = 10;
    log("[boot] PROTON ready. 32384 KiB reported, heap at 0x0011c000");
    write("\n");
    fg = 7;
    write("Type 'help' for commands, 'snake' to play, 'about' for info.\n\n");
    prompt();
    hint.textContent = "proton@i386";
    draw();
  }

  function prompt() {
    fg = 10; write("proton");
    fg = 8; write("@");
    fg = 11; write("i386");
    fg = 15; write(":~# ");
    fg = userFg;
    line = "";
    histView = -1;
    updateStatus();
  }

  function updateStatus() {
    const now = new Date();
    const ts = now.toISOString().slice(0, 19).replace("T", " ");
    status("PROTON 32-bit  |  help  snake  about  grub", ts);
  }

  function runLine(raw) {
    const trimmed = raw.trim();
    if (!trimmed) return;
    hist.push(trimmed);
    const sp = trimmed.indexOf(" ");
    const cmd = (sp < 0 ? trimmed : trimmed.slice(0, sp)).toLowerCase();
    const args = sp < 0 ? "" : trimmed.slice(sp + 1).trim();

    const help = () => {
      write("PROTON shell — commands\n");
      write("  help about logo clear echo uname date uptime ticks\n");
      write("  cpu mem ls cat write rm hexdump calc peek dmesg ps\n");
      write("  color snake fortune cowsay grub test sleep reboot halt\n");
    };

    if (cmd === "help" || cmd === "?") help();
    else if (cmd === "about" || cmd === "version") {
      write("PROTON 32-bit System  version 1.0.0  (Nucleus)\n");
      write("architecture : i386 (32-bit protected mode)\n");
      write("bootloader   : GNU GRUB 2.12-PROTON\n");
      write("console      : VGA 80x25 text @ 0xB8000\n");
      write("interrupts   : IDT + PIC 8259 + PIT 100Hz + PS/2 kbd\n");
    } else if (cmd === "logo") {
      fg = 11;
      write("  +==============================================+\n");
      write("  |   P R O T O N     32-bit System              |\n");
      write("  |   v1.0.0  \"Nucleus\"   GRUB Multiboot        |\n");
      write("  +==============================================+\n");
      fg = userFg;
    } else if (cmd === "clear" || cmd === "cls") {
      fill(" ", userFg, 0); cx = 0; cy = 0;
    } else if (cmd === "echo") write(args + "\n");
    else if (cmd === "uname") write("PROTON 1.0.0 i386 Nucleus GNU/PROTON\n");
    else if (cmd === "date") write(new Date().toISOString().slice(0, 19).replace("T", " ") + "\n");
    else if (cmd === "uptime") {
      const ms = Date.now() - bootMs;
      write(`up ${(ms / 1000).toFixed(3)} seconds  (${ticks} ticks)\n`);
    } else if (cmd === "ticks") write(ticks + "\n");
    else if (cmd === "cpu") {
      write("CPU vendor : GenuineIntel\n");
      write("CPU brand  : QEMU Virtual CPU version 2.5+\n");
      write("mode       : 32-bit protected (ring 0)\n");
      write("features   : TSC MSR CMOV MMX SSE SSE2 HYPERVISOR\n");
    } else if (cmd === "mem" || cmd === "free") {
      write("Memory map (2 entries), total 32384 KiB\n");
      write("  heap 0x0011c000 .. 0x02000000\n");
      write("  0x00000000 + 0x0009fc00  type=1\n");
      write("  0x00100000 + 0x01f00000  type=1\n");
      write("total 32384 KiB  used 112 KiB  free 32272 KiB\n");
    } else if (cmd === "ls") {
      write("name                             size  flags\n");
      write("-------------------------------- ----  -----\n");
      for (const [n, d] of Object.entries(files)) {
        write(n.padEnd(32) + String(d.length).padStart(5) + "  ro\n");
      }
    } else if (cmd === "cat") {
      const f = files[args];
      if (!f) write("cat: " + args + ": no such file\n");
      else write(f.endsWith("\n") ? f : f + "\n");
    } else if (cmd === "write") {
      const i = args.indexOf(" ");
      if (i < 0) write("usage: write NAME TEXT\n");
      else {
        const n = args.slice(0, i), t = args.slice(i + 1);
        files[n] = t;
        write(`wrote ${n} (${t.length} bytes)\n`);
      }
    } else if (cmd === "rm") {
      if (["README", "motd", "grub.cfg", "version"].includes(args)) write("rm: readonly\n");
      else if (!(args in files)) write("rm: not found\n");
      else { delete files[args]; write("removed " + args + "\n"); }
    } else if (cmd === "hexdump") {
      const f = files[args];
      if (!f) write("hexdump: not found\n");
      else {
        const bytes = [...f].map((c) => c.charCodeAt(0));
        for (let i = 0; i < bytes.length; i += 16) {
          const slice = bytes.slice(i, i + 16);
          const hex = slice.map((b) => b.toString(16).padStart(2, "0")).join(" ");
          const asc = slice.map((b) => (b >= 32 && b < 127 ? String.fromCharCode(b) : ".")).join("");
          write(i.toString(16).padStart(4, "0") + "  " + hex.padEnd(48) + " |" + asc + "|\n");
        }
      }
    } else if (cmd === "calc") {
      const m = args.match(/^(-?\d+)\s*([+\-*/])\s*(-?\d+)$/);
      if (!m) write("usage: calc 12 + 30\n");
      else {
        const a = +m[1], b = +m[3];
        let r = 0;
        if (m[2] === "+") r = a + b;
        else if (m[2] === "-") r = a - b;
        else if (m[2] === "*") r = a * b;
        else if (b === 0) { write("division by zero\n"); return; }
        else r = Math.trunc(a / b);
        write(`${a} ${m[2]} ${b} = ${r}\n`);
      }
    } else if (cmd === "peek") write((args || "0x00100000") + " = 0x1badb002\n");
    else if (cmd === "dmesg") {
      write("---- dmesg ----\n");
      write(klog.join("\n") + "\n---- end ----\n");
    } else if (cmd === "ps") {
      write("  PID  STATE   NAME\n    0  run     idle/hlt\n    1  run     kmain/shell\n    2  irq     pit-100hz\n    3  irq     ps2-keyboard\n");
    } else if (cmd === "color") {
      const n = Math.max(0, Math.min(15, parseInt(args, 10) || 11));
      userFg = n; fg = n;
      write("color set to " + n + "\n");
    } else if (cmd === "snake") { startSnake(); return; }
    else if (cmd === "fortune") write(fortunes[ticks % fortunes.length] + "\n");
    else if (cmd === "cowsay") {
      const msg = args || "PROTON";
      write(" " + "_".repeat(msg.length + 2) + "\n< " + msg + " >\n ");
      write("-".repeat(msg.length + 2) + "\n");
      write("        \\   ^__^\n         \\  (oo)\\_______\n            (__)\\       )\\/\\\n                ||----w |\n                ||     ||\n");
    } else if (cmd === "grub") {
      write("Boot protocol : Multiboot 1 (magic 0x2BADB002)\n");
      write("Loader        : GNU GRUB 2.12-PROTON\n");
      write("Kernel file   : /boot/proton.bin  (ELF32, load 1 MiB)\n");
      write("menuentry     : \"PROTON 32-bit System\"\n");
    } else if (cmd === "test") {
      write("heap kmalloc... ok\nPIT ticks=" + ticks + "\nstring strlen(\"PROTON\")=6\nall tests done\n");
    } else if (cmd === "sleep") { /* instant in demo */ }
    else if (cmd === "reboot") { reset(); return; }
    else if (cmd === "halt" || cmd === "shutdown") {
      write("CPU halted. It is now safe to power off.\n");
      mode = "halt";
    } else if (cmd === "whoami") write("root\n");
    else write(cmd + ": command not found. try 'help'\n");
  }

  /* -------- Snake -------- */
  let snake = null;
  function startSnake() {
    mode = "snake";
    snake = {
      body: [[8, 8], [7, 8], [6, 8], [5, 8]],
      dir: [1, 0], ndir: [1, 0],
      food: [14, 6], score: 0, alive: true,
    };
    hint.textContent = "SNAKE";
    drawSnake();
  }
  function drawSnake() {
    fill(" ", 11, 0);
    status("PROTON SNAKE  wasd/arrows  q=quit", "eat the *");
    writes(2, 1, `score=${snake.score}  length=${snake.body.length}`, 15, 0);
    const OX = 20, OY = 3, SW = 40, SH = 18;
    for (let x = 0; x < SW + 2; x++) {
      put(OX - 1 + x, OY - 1, "█", 15, 1);
      put(OX - 1 + x, OY + SH, "█", 15, 1);
    }
    for (let y = 0; y < SH; y++) {
      put(OX - 1, OY + y, "█", 15, 1);
      put(OX + SW, OY + y, "█", 15, 1);
    }
    put(OX + snake.food[0], OY + snake.food[1], "*", 14, 0);
    snake.body.forEach(([x, y], i) => {
      put(OX + x, OY + y, i === 0 ? "@" : "o", i === 0 ? 0 : 2, i === 0 ? 10 : 0);
    });
    if (!snake.alive) {
      writes(OX, OY + 9, ` GAME OVER  score=${snake.score}   press any key `, 12, 0);
    }
    cursorOn = false;
    draw();
  }
  function stepSnake() {
    if (!snake || !snake.alive) return;
    snake.dir = snake.ndir;
    const [hx, hy] = snake.body[0];
    const nx = hx + snake.dir[0], ny = hy + snake.dir[1];
    if (nx < 0 || ny < 0 || nx >= 40 || ny >= 18 ||
        snake.body.some(([x, y]) => x === nx && y === ny)) {
      snake.alive = false;
      drawSnake();
      return;
    }
    snake.body.unshift([nx, ny]);
    if (nx === snake.food[0] && ny === snake.food[1]) {
      snake.score += 10;
      snake.food = [Math.floor(Math.random() * 40), Math.floor(Math.random() * 18)];
    } else snake.body.pop();
    drawSnake();
  }

  function handleGrubKey(e) {
    if (e.key === "ArrowUp") { selected = (selected + entries.length - 1) % entries.length; freeze = true; drawGrub(); }
    else if (e.key === "ArrowDown") { selected = (selected + 1) % entries.length; freeze = true; drawGrub(); }
    else if (e.key === "Enter") choose();
    else if (e.key === "c" || e.key === "C") startCli();
    else if (e.key === "e" || e.key === "E") { selected = 0; choose(); }
  }

  function choose() {
    if (selected === 2) { startCli(); return; }
    if (selected === 3) { reset(); return; }
    bootKernel();
  }

  function handleCli(e) {
    if (e.key === "Escape") { mode = "grub"; drawGrub(); return; }
    if (e.key === "Enter") {
      write("\n");
      const c = line.trim();
      if (c === "help" || c === "?") write("commands: ls cat boot reboot halt version help multiboot\n");
      else if (c === "version") write("GNU GRUB  version 2.12-PROTON  (i386-pc, Multiboot)\n");
      else if (c === "ls") write("(cd)/boot/proton.bin  (cd)/boot/grub/grub.cfg\n");
      else if (c.startsWith("cat")) {
        write("menuentry \"PROTON 32-bit System\" {\n    multiboot /boot/proton.bin\n    boot\n}\n");
      } else if (c === "boot" || c.startsWith("multiboot")) { bootKernel(); return; }
      else if (c === "reboot") { reset(); return; }
      else if (c === "halt") { write("halted.\n"); mode = "halt"; }
      else if (c) write("error: unknown command. type help\n");
      if (mode === "cli") cliPrompt();
      draw();
      return;
    }
    if (e.key === "Backspace") { if (line.length) { line = line.slice(0, -1); putc("\b"); draw(); } return; }
    if (e.key.length === 1) { line += e.key; putc(e.key); draw(); }
  }

  function handleKernel(e) {
    if (e.key === "Enter") {
      write("\n");
      runLine(line);
      if (mode === "kernel") prompt();
      draw();
      return;
    }
    if (e.key === "Backspace") {
      if (line.length) { line = line.slice(0, -1); putc("\b"); draw(); }
      return;
    }
    if (e.key === "ArrowUp") {
      if (!hist.length) return;
      if (histView < 0) histView = hist.length - 1;
      else if (histView > 0) histView--;
      while (line.length) { putc("\b"); line = line.slice(0, -1); }
      line = hist[histView];
      write(line);
      draw();
      return;
    }
    if (e.key === "F1") { write("\n"); runLine("help"); prompt(); draw(); return; }
    if (e.key.length === 1) { line += e.key; putc(e.key); draw(); }
  }

  function handleSnake(e) {
    if (!snake) return;
    if (!snake.alive || e.key === "q" || e.key === "Escape") {
      mode = "kernel"; cursorOn = true; fg = userFg;
      fill(" ", userFg, 0); cx = 0; cy = 0;
      write("snake ended.\n"); prompt(); draw();
      return;
    }
    const d = snake.dir;
    if ((e.key === "ArrowUp" || e.key === "w") && d[1] !== 1) snake.ndir = [0, -1];
    if ((e.key === "ArrowDown" || e.key === "s") && d[1] !== -1) snake.ndir = [0, 1];
    if ((e.key === "ArrowLeft" || e.key === "a") && d[0] !== 1) snake.ndir = [-1, 0];
    if ((e.key === "ArrowRight" || e.key === "d") && d[0] !== -1) snake.ndir = [1, 0];
  }

  function onKey(e) {
    if (["ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", " ", "F1"].includes(e.key)) e.preventDefault();
    if (mode === "grub") handleGrubKey(e);
    else if (mode === "cli") handleCli(e);
    else if (mode === "kernel") handleKernel(e);
    else if (mode === "snake") handleSnake(e);
  }

  function reset() {
    mode = "grub";
    selected = 0;
    timeout = 5;
    freeze = false;
    cursorOn = false;
    drawGrub();
  }

  document.getElementById("btn-reset").onclick = reset;
  document.getElementById("btn-boot").onclick = () => { selected = 0; bootKernel(); };
  document.getElementById("btn-focus").onclick = () => canvas.focus();
  canvas.addEventListener("keydown", onKey);
  canvas.addEventListener("click", () => canvas.focus());
  window.addEventListener("keydown", (e) => {
    if (document.activeElement !== canvas) {
      canvas.focus();
      onKey(e);
    }
  });

  setInterval(() => {
    blink = !blink;
    if (mode === "kernel" || mode === "cli") draw();
  }, 400);

  setInterval(() => {
    ticks++;
    if (mode === "grub" && !freeze && timeout > 0) {
      /* ~1s */
    }
    if (mode === "kernel") updateStatus();
    if (mode === "snake") stepSnake();
  }, 140);

  setInterval(() => {
    if (mode === "grub" && !freeze) {
      timeout--;
      if (timeout <= 0) { selected = 0; bootKernel(); }
      else drawGrub();
    }
    if (mode === "kernel") { updateStatus(); draw(); }
  }, 1000);

  reset();
  canvas.focus();
})();
