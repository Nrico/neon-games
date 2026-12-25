"use strict";
const $ = id => document.getElementById(id);
const el = (tag, props = {}, ...kids) => { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; };
const CHIP = "ESP32-S3", FLASH = "4MB", APP_AT = 0x10000;
const calm = matchMedia("(prefers-reduced-motion:reduce)").matches;

// ---- the games' own 5x7 font ------------------------------------------------
const glyph = ch => DATA.font.slice((ch.charCodeAt(0) - 32) * 5, (ch.charCodeAt(0) - 32) * 5 + 5);
function pixels(text, put) {
  [...text].forEach((ch, i) => glyph(ch).forEach((col, x) => { for (let y = 0; y < 7; y++) if (col >> y & 1) put(i * 6 + x, y); }));
}
function pixelTitle(name) {
  const words = name.split(" "), w = 36;   // one width for all, so the titles match
  let d = "";
  words.forEach((word, row) => pixels(word, (x, y) => d += `M${x + (w - word.length * 6) / 2} ${y + row * 9}h1v1h-1z`));
  return `<svg viewBox="0 0 ${w + 1} 17" aria-hidden="true" shape-rendering="crispEdges"><path d="${d}" fill="var(--under)" transform="translate(.55 .55)"/><path d="${d}" fill="var(--top)"/></svg>`;
}
function screenText(g, text, y, size, color) {
  let x0 = Math.round(64 - (text.length * 6 - 1) * size / 2);
  g.fillStyle = color;
  pixels(text, (x, py) => g.fillRect(x0 + x * size, y + py * size, size, size));
}

// ---- the shelf --------------------------------------------------------------
let chosen = 0, busy = false;
const panels = DATA.collections.map((c, i) => {
  const canvas = el("canvas", { width: 128, height: 128 });
  canvas.setAttribute("role", "img");
  const p = { c, canvas, g: canvas.getContext("2d"), at: 0, cycling: !calm, overlay: null, imgs: c.games.map(x => Object.assign(new Image(), { src: x.img })) };
  p.pick = el("button", { className: "pick", innerHTML: pixelTitle(c.name), onclick: () => choose(i) });
  p.pick.setAttribute("role", "radio"); p.pick.setAttribute("aria-label", c.name);
  p.pick.onkeydown = e => {
    const d = { ArrowRight: 1, ArrowDown: 1, ArrowLeft: -1, ArrowUp: -1 }[e.key];
    if (d && !busy) { e.preventDefault(); choose((i + d + panels.length) % panels.length); panels[chosen].pick.focus(); }
  };
  p.line = el("p", { className: "line" });
  p.tabs = c.games.map((x, n) => el("button", { textContent: x.name, onclick: () => { p.cycling = false; choose(i); show(p, n); } }));
  const key = (t, label, f) => { const b = el("button", { textContent: t, onclick: f }); b.setAttribute("aria-label", label); return b; };
  const step = d => () => { p.cycling = false; show(p, (p.at + d + c.games.length) % c.games.length); };
  p.el = el("section", { className: `panel ${c.id}` }, p.pick, el("p", { className: "about", textContent: c.about }),
    el("div", { className: "board" }, canvas, el("div", { className: "keys" },
      key("L", "Previous game", step(-1)), key("OK", `Choose ${c.name}`, () => choose(i)), key("R", "Next game", step(1)))),
    p.line, el("ul", { className: "games" }, ...p.tabs.map(t => el("li", {}, t))));
  $("shelf").append(p.el);
  p.imgs.forEach(im => im.onload = () => draw(p));
  return p;
});
function draw(p) {
  const im = p.imgs[p.at];
  if (im.complete && im.naturalWidth) p.g.drawImage(im, 0, 0);
  if (!p.overlay) return;
  const { word, pct } = p.overlay;
  p.g.fillStyle = "rgba(8,2,22,.78)"; p.g.fillRect(0, 36, 128, 56);
  screenText(p.g, word, 43, 1, "#ffffff");
  if (pct == null) return;
  screenText(p.g, pct + "%", 55, 3, "#ffd640");
  p.g.fillStyle = "#3b2f5c"; p.g.fillRect(14, 82, 100, 4);
  p.g.fillStyle = "#00f0ff"; p.g.fillRect(14, 82, pct, 4);
}
function show(p, n) {
  p.at = n;
  const x = p.c.games[n];
  p.line.textContent = x.line;
  p.canvas.setAttribute("aria-label", `${x.name} on the board’s screen`);
  p.tabs.forEach((t, k) => t.setAttribute("aria-current", k === n));
  draw(p);
}
function choose(i) {
  if (busy) return;
  const moved = i !== chosen;
  chosen = i;
  panels.forEach((p, k) => {
    p.el.classList.toggle("on", k === i);
    p.pick.setAttribute("aria-checked", k === i); p.pick.tabIndex = k === i ? 0 : -1;
    if (p.overlay) { p.overlay = null; draw(p); }
  });
  $("dock").className = panels[i].c.id;
  $("pause").textContent = panels[i].c.pause;
  if (moved || !$("head").textContent) idle();
}
setInterval(() => { const p = panels[chosen]; if (p.cycling && !busy && !p.overlay && !document.hidden) show(p, (p.at + 1) % p.c.games.length); }, 3200);

// ---- what the dock says -----------------------------------------------------
function say(head, text = "", buttons = []) {
  $("head").textContent = head; $("text").textContent = text;
  $("act").replaceChildren(...buttons.map(([label, f, quiet]) => el("button", { textContent: label, onclick: f, className: quiet ? "quiet" : "" })));
}
function progress(pct, word) {
  $("bar").hidden = pct == null;
  if (pct != null) { $("bar").firstChild.style.width = pct + "%"; $("bar").setAttribute("aria-valuenow", pct); }
  const p = panels[chosen];
  p.overlay = word ? { word, pct } : null; draw(p);
}
const installButton = (label = `Install ${panels[chosen].c.name}`) => [label, install];
function idle() {
  if (!navigator.serial) return say("Open this page in Chrome or Edge on a computer", "This browser can’t talk to USB boards. Safari, Firefox and phones don’t support it.");
  say(panels[chosen].c.name, "Plug the board into this computer with a USB-C cable.", [installButton()]);
}

// ---- installing -------------------------------------------------------------
async function unpack(text) {
  const raw = Uint8Array.from(atob(text), ch => ch.charCodeAt(0));
  return new Uint8Array(await new Response(new Blob([raw]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer());
}
class Stop extends Error { constructor(head, text) { super(head); this.head = head; this.text = text; } }

// What is on the board now: a collection (an older build of one sets `aged`),
// "blank", or null for anything else.
async function whatsThere(loader) {
  for (const c of DATA.collections)
    for (const [size, md5] of [[c.size, c.md5], ...(c.older || [])])
      if (await loader.flashMd5sum(APP_AT, size) === md5) return { c, aged: md5 !== c.md5 };
  return (await loader.readFlash(APP_AT, 16)).every(b => b === 0xff) ? "blank" : null;
}
const ask = (head, text, yes, no) => new Promise(done => progress(null) || say(head, text, [[yes, () => done(true)], [no, () => done(false), true]]));

async function install() {
  if (busy) return;
  let port;
  try { port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }] }); }
  catch (e) {
    if (e.name === "NotFoundError") return say("No board chosen", "Press Install and pick “USB JTAG/serial debug unit” in the list. If the list is empty, see “If the board isn’t found” below.", [installButton()]);
    return say("The browser wouldn’t open the board list", e.message, [installButton("Try again")]);
  }
  busy = true; document.body.classList.add("busy");
  const { c } = panels[chosen];
  const transport = new esptool.Transport(port, false);
  let stage = "connect", loader, end;
  const log = [];
  try {
    say("Connecting to the board", "Keep it plugged in."); progress(null, "CONNECTING");
    loader = new esptool.ESPLoader({ transport, baudrate: 115200, romBaudrate: 115200, terminal: { clean() {}, writeLine: s => log.push(s), write: s => log.push(s) } });
    await loader.main();
    stage = "check";
    if (loader.chip.CHIP_NAME !== CHIP) throw new Stop("This isn’t an S3 Mini Pro", `The board has an ${loader.chip.CHIP_NAME} chip and these games need an ${CHIP}. Nothing was changed.`);
    const size = await loader.detectFlashSize();
    if (size !== FLASH) throw new Stop("This isn’t an S3 Mini Pro", `It has the right chip but ${size || "an unknown amount"} of storage, where the S3 Mini Pro has ${FLASH}. Nothing was changed.`);
    say("Checking what’s on the board");
    const now = await whatsThere(loader);
    let go = true;
    if (now?.c === c && !now.aged) go = await ask(`This board already has ${c.name}`, "It’s the same version. Installing again is safe and keeps your scores.", "Install again", "Leave it");
    else if (now === null) go = await ask("There’s something else on this board", "It could be another project, an older version of these games, or an install that didn’t finish. Installing replaces it, and this page can’t bring it back.", `Replace it with ${c.name}`, "Leave it");
    if (!go) end = () => say("Nothing was changed", "The board is running what it had before.", [installButton()]);
    else {
      stage = "write";
      const was = now?.c === c && now.aged ? "Updating the copy on the board. " : now?.c && now.c !== c ? `Replacing ${now.c.name}. ` : "";
      say(`Installing ${c.name}`, was + "Don’t unplug the board or close this page."); progress(0, "INSTALLING");
      const fileArray = [];
      for (const b of DATA.boot) fileArray.push({ address: b.address, data: await unpack(b.data) });
      fileArray.push({ address: APP_AT, data: await unpack(c.app) });
      const sizes = fileArray.map(f => f.data.length), all = sizes.reduce((a, b) => a + b);
      // Every part is read back as a checksum by the board; a mismatch throws.
      await loader.writeFlash({ fileArray, flashMode: "keep", flashFreq: "keep", flashSize: "keep", eraseAll: false, compress: true,
        reportProgress: (i, done, total) => progress(Math.floor(100 * (sizes.slice(0, i).reduce((a, b) => a + b, 0) + sizes[i] * done / total) / all), "INSTALLING") });
      stage = "done";
      end = () => { say(`${c.name} is on your board`, ["It’s restarting now. If it shows a test card, press any button on the board when the card has no red edge. If the screen stays dark, unplug the board and plug it back in.", c.after].filter(Boolean).join(" "), [installButton("Install on another board")]); progress(null, "INSTALLED"); };
    }
  } catch (e) {
    console.error(stage, e, log.join("\n"));
    end = () => {
      progress(null);
      const again = [installButton("Try again")];
      if (e instanceof Stop) say(e.head, e.text, again);
      else if (stage === "write") say("The install didn’t finish", "The board won’t start until it does. Check the cable, then press Try again.", again);
      else if (stage === "connect" && /open/i.test(e.message)) say("Another program is using the board", "Close any serial monitor or other tab that is connected to it, then try again.", again);
      else say("The board didn’t answer", "Nothing was changed. Unplug it, hold L while you plug it back in, then let go and try again.", again);
    };
  }
  if (loader && loader.chip) try { await loader.after("hard_reset"); } catch (e) { console.warn("reset", e); }
  try { await transport.disconnect(); } catch (e) { console.warn("close", e); }
  busy = false; document.body.classList.remove("busy");
  progress(null);
  end();
}
addEventListener("beforeunload", e => { if (busy) e.preventDefault(); });

panels.forEach(p => show(p, 0));
const wanted = DATA.collections.findIndex(c => "#" + c.id === location.hash);
choose(wanted < 0 ? 0 : wanted);
