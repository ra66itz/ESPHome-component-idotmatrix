#pragma once

// Malmodus-Seite: 32x32-Pixel selbst malen und ans Panel schicken.
// Wird vom idotmatrix-Component unter /mal ausgeliefert (siehe handleRequest).
// Reines HTML/CSS/JS, keine externen Abhaengigkeiten, laeuft offline am Geraet.

#include <cstddef>

static const char MALMODUS_HTML[] = R"MALPAGE(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Malmodus &middot; iDotMatrix Panel</title>
<style>
  :root {
    --gruen: #2ea043;
    --gruen-dunkel: #237a33;
    --text: #1f2328;
    --grau: #59636e;
    --linie: #d1d9e0;
    --karte: #ffffff;
    --hintergrund: #f6f8fa;
    --tinte: #ffffff;
  }
  * { box-sizing: border-box; }
  body {
    margin: 0;
    font-family: -apple-system, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif;
    background: var(--hintergrund);
    color: var(--text);
    line-height: 1.45;
  }
  header { background: #0d1117; color: #e6edf3; padding: 16px 20px; }
  header .innen { max-width: 560px; margin: 0 auto; display: flex; align-items: baseline; gap: 12px; }
  header h1 { margin: 0; font-size: 21px; }
  header a { color: #9da7b3; font-size: 14px; }
  main { max-width: 560px; margin: 0 auto; padding: 16px 16px 48px; }
  .karte {
    background: var(--karte);
    border: 1px solid var(--linie);
    border-radius: 10px;
    padding: 16px;
  }
  .brett-rahmen {
    position: relative;
    width: 100%;
    max-width: 416px;
    margin: 0 auto;
  }
  canvas {
    display: block;
    width: 100%;
    height: auto;
    aspect-ratio: 1 / 1;
    background: #111;
    border-radius: 6px;
    image-rendering: pixelated;
    touch-action: none;
    cursor: crosshair;
  }
  .zeile { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; margin-top: 12px; }
  .zeile.tools { justify-content: center; }
  button {
    font: inherit;
    font-size: 14px;
    padding: 7px 13px;
    border-radius: 6px;
    border: 1px solid var(--linie);
    background: #fff;
    color: var(--text);
    cursor: pointer;
  }
  button:hover { border-color: #afb8c1; }
  button.aktiv { background: var(--gruen); border-color: var(--gruen-dunkel); color: #fff; font-weight: 600; }
  button:disabled { opacity: 0.45; cursor: default; }
  .farben { justify-content: center; }
  .farbe {
    width: 28px; height: 28px;
    padding: 0;
    border-radius: 50%;
    border: 2px solid #d0d7de;
  }
  .farbe.aktiv { border-color: #1f2328; box-shadow: 0 0 0 2px #fff, 0 0 0 4px var(--gruen); }
  input[type=color] { width: 34px; height: 30px; padding: 0; border: 1px solid var(--linie); border-radius: 6px; background: #fff; }
  .status {
    display: flex;
    align-items: center;
    gap: 8px;
    font-size: 14px;
    color: var(--grau);
    margin-top: 14px;
    min-height: 22px;
  }
  .punkt {
    width: 9px; height: 9px; border-radius: 50%;
    background: #cf222e;
    flex: none;
  }
  .punkt.ok { background: var(--gruen); }
  .melde { margin-left: auto; }
  .melde.fehler { color: #cf222e; }
  .melde.ok { color: var(--gruen-dunkel); }
  .hinweis { font-size: 13px; color: var(--grau); margin: 10px 0 0; text-align: center; }
</style>
</head>
<body>
<header>
  <div class="innen">
    <h1>Malmodus</h1>
    <a href="/">&larr; Ger&auml;teseite</a>
  </div>
</header>
<main>
  <div class="karte">
    <div class="brett-rahmen">
      <canvas id="brett" width="32" height="32" aria-label="32 mal 32 Malfl&auml;che"></canvas>
    </div>

    <div class="zeile tools">
      <button id="t-stift" class="aktiv" title="Pixel setzen">Stift</button>
      <button id="t-radierer" title="Pixel l&ouml;schen">Radierer</button>
      <button id="t-eimer" title="Fl&auml;che f&uuml;llen">Eimer</button>
      <button id="r-undo" title="Letzten Schritt zur&uuml;ck">R&uuml;ckg&auml;ngig</button>
      <button id="leeren" title="Alles l&ouml;schen">Leeren</button>
    </div>

    <div class="zeile farben" id="farben"></div>

    <div class="zeile tools">
      <button id="vorlage-herz" title="Herz einzeichnen">Herz</button>
      <button id="vorlage-smiley" title="Smiley einzeichnen">Smiley</button>
    </div>

    <div class="status">
      <span class="punkt" id="punkt"></span>
      <span id="verbindung">Verbinde &hellip;</span>
      <span class="melde" id="melde"></span>
    </div>
    <p class="hinweis">Malen &ndash; das Bild geht sofort ans Panel. Farbe antippen wechselt die Farbe des ganzen Bildes.</p>
  </div>
</main>
<script>
(() => {
  const N = 32, PIX = N * N;
  const brett = document.getElementById("brett");
  const ctx = brett.getContext("2d");
  const punkt = document.getElementById("punkt");
  const verbindung = document.getElementById("verbindung");
  const melde = document.getElementById("melde");

  let bild = new Uint8Array(PIX);       // 0 = aus, 1 = an
  let farbe = "#ffffff";
  let werkzeug = "stift";
  let zieht = false;
  let letzteZelle = null;
  let undo = [];
  let sendeTimer = null;

  function farbeRgb(hex) {
    const n = parseInt(hex.slice(1), 16);
    return [(n >> 16) & 255, (n >> 8) & 255, n & 255];
  }

  function malen() {
    ctx.fillStyle = "#111";
    ctx.fillRect(0, 0, N, N);
    ctx.fillStyle = farbe;
    for (let y = 0; y < N; y++) {
      for (let x = 0; x < N; x++) {
        if (bild[y * N + x]) ctx.fillRect(x, y, 1, 1);
      }
    }
  }

  function zelleAusEreignis(e) {
    const r = brett.getBoundingClientRect();
    const x = Math.floor((e.clientX - r.left) / r.width * N);
    const y = Math.floor((e.clientY - r.top) / r.height * N);
    if (x < 0 || x >= N || y < 0 || y >= N) return null;
    return [x, y];
  }

  function sicherung() {
    undo.push(bild.slice());
    if (undo.length > 20) undo.shift();
    document.getElementById("r-undo").disabled = false;
  }

  function linie(a, b, wert) {
    let [x0, y0] = a, [x1, y1] = b;
    const dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0);
    const sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    let fehler = dx + dy;
    for (;;) {
      bild[y0 * N + x0] = wert;
      if (x0 === x1 && y0 === y1) break;
      const e2 = 2 * fehler;
      if (e2 >= dy) { fehler += dy; x0 += sx; }
      if (e2 <= dx) { fehler += dx; y0 += sy; }
    }
  }

  function fuelle(x, y) {
    const alt = bild[y * N + x];
    const neu = werkzeug === "radierer" ? 0 : 1;
    if (alt === neu) return false;
    const stapel = [y * N + x];
    while (stapel.length) {
      const i = stapel.pop();
      if (bild[i] !== alt) continue;
      bild[i] = neu;
      const px = i % N, py = (i / N) | 0;
      if (px > 0) stapel.push(i - 1);
      if (px < N - 1) stapel.push(i + 1);
      if (py > 0) stapel.push(i - N);
      if (py < N - 1) stapel.push(i + N);
    }
    return true;
  }

  function zeichne(e) {
    const z = zelleAusEreignis(e);
    if (!z) { letzteZelle = null; return; }
    if (werkzeug === "eimer") return;
    const wert = werkzeug === "radierer" ? 0 : 1;
    if (letzteZelle) linie(letzteZelle, z, wert); else bild[z[1] * N + z[0]] = wert;
    letzteZelle = z;
    malen();
  }

  brett.addEventListener("pointerdown", (e) => {
    brett.setPointerCapture(e.pointerId);
    zieht = true;
    letzteZelle = null;
    sicherung();
    const z = zelleAusEreignis(e);
    if (z && werkzeug === "eimer") {
      if (fuelle(z[0], z[1])) { malen(); senden(); } else { undo.pop(); }
    } else {
      zeichne(e);
    }
    e.preventDefault();
  });
  brett.addEventListener("pointermove", (e) => { if (zieht) zeichne(e); });
  const ende = () => {
    if (!zieht) return;
    zieht = false;
    letzteZelle = null;
    if (werkzeug !== "eimer") senden();
  };
  brett.addEventListener("pointerup", ende);
  brett.addEventListener("pointercancel", ende);

  function waehleWerkzeug(w) {
    werkzeug = w;
    document.getElementById("t-stift").classList.toggle("aktiv", w === "stift");
    document.getElementById("t-radierer").classList.toggle("aktiv", w === "radierer");
    document.getElementById("t-eimer").classList.toggle("aktiv", w === "eimer");
  }
  document.getElementById("t-stift").onclick = () => waehleWerkzeug("stift");
  document.getElementById("t-radierer").onclick = () => waehleWerkzeug("radierer");
  document.getElementById("t-eimer").onclick = () => waehleWerkzeug("eimer");

  document.getElementById("r-undo").onclick = () => {
    if (!undo.length) return;
    bild = undo.pop();
    document.getElementById("r-undo").disabled = undo.length === 0;
    malen();
    senden();
  };
  document.getElementById("leeren").onclick = () => {
    sicherung();
    bild = new Uint8Array(PIX);
    malen();
    senden();
  };

  // Farbpalette: helle Toene, damit es auf dem dunklen Panel leuchtet
  const palettenFarben = ["#ffffff", "#ff3b30", "#ff9500", "#ffd60a", "#34c759", "#00e5ff", "#0a84ff", "#bf5af2"];
  const farbenBox = document.getElementById("farben");
  function waehleFarbe(hex) {
    farbe = hex;
    document.querySelectorAll(".farbe").forEach((b) => b.classList.toggle("aktiv", b.dataset.farbe === hex));
    malen();
    senden();
  }
  palettenFarben.forEach((hex) => {
    const b = document.createElement("button");
    b.className = "farbe";
    b.style.background = hex;
    b.dataset.farbe = hex;
    b.title = hex;
    b.onclick = () => waehleFarbe(hex);
    farbenBox.appendChild(b);
  });
  const eigenes = document.createElement("input");
  eigenes.type = "color";
  eigenes.value = "#ffffff";
  eigenes.title = "Eigene Farbe";
  eigenes.addEventListener("change", () => {
    document.querySelectorAll(".farbe").forEach((b) => b.classList.remove("aktiv"));
    waehleFarbe(eigenes.value);
  });
  farbenBox.appendChild(eigenes);
  document.querySelector('.farbe[data-farbe="#ffffff"]').classList.add("aktiv");

  // Vorlagen
  function setzeVorlage(nr) {
    sicherung();
    bild = new Uint8Array(PIX);
    if (nr === 1) {
      // Herz: (x^2+y^2-1)^3 - x^2*y^3 <= 0
      for (let y = 0; y < N; y++) {
        for (let x = 0; x < N; x++) {
          const nx = (x - 15.5) / 11.5, ny = (15.5 - y) / 11.5;
          const h = Math.pow(nx * nx + ny * ny - 1, 3) - nx * nx * ny * ny * ny;
          if (h <= 0) bild[y * N + x] = 1;
        }
      }
    } else {
      // Smiley: Ring, Augen, Mund
      const setz = (x, y) => { if (x >= 0 && x < N && y >= 0 && y < N) bild[Math.round(y) * N + Math.round(x)] = 1; };
      for (let y = 0; y < N; y++) {
        for (let x = 0; x < N; x++) {
          const d = Math.hypot(x - 15.5, y - 15.5);
          if (d >= 12.6 && d <= 14.4) bild[y * N + x] = 1;
        }
      }
      setz(9, 11); setz(10, 11); setz(9, 12); setz(10, 12);
      setz(21, 11); setz(22, 11); setz(21, 12); setz(22, 12);
      for (let a = 0.35; a <= 2.79; a += 0.03) setz(15.5 + 9.5 * Math.cos(a), 15.5 + 9.5 * Math.sin(a));
    }
    malen();
    senden();
  }
  document.getElementById("vorlage-herz").onclick = () => setzeVorlage(1);
  document.getElementById("vorlage-smiley").onclick = () => setzeVorlage(2);

  // Bitmap -> URL-sicheres Base64 (Padding weggelassen, 171 Zeichen für 128 Byte)
  function kodiere() {
    const bytes = new Uint8Array(128);
    for (let p = 0; p < PIX; p++) if (bild[p]) bytes[p >> 3] |= 1 << (p & 7);
    let s = "";
    for (let i = 0; i < 128; i++) s += String.fromCharCode(bytes[i]);
    return btoa(s).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
  }

  function melden(text, klasse) {
    melde.textContent = text;
    melde.className = "melde" + (klasse ? " " + klasse : "");
  }

  async function senden() {
    if (sendeTimer) { clearTimeout(sendeTimer); sendeTimer = null; }
    const [r, g, b] = farbeRgb(farbe);
    melden("Sende \u2026", "");
    try {
      const antwort = await fetch("/mal/set?v=" + kodiere() + "&r=" + r + "&g=" + g + "&b=" + b, { method: "POST" });
      if (!antwort.ok) throw new Error(await antwort.text() || ("HTTP " + antwort.status));
      melden("Gesendet", "ok");
    } catch (fehler) {
      melden("Nicht gesendet: " + fehler.message, "fehler");
    }
  }
  function sendenSpaeter() {
    if (sendeTimer) clearTimeout(sendeTimer);
    sendeTimer = setTimeout(() => { sendeTimer = null; senden(); }, 250);
  }

  // Verbindungsanzeige (Panel-BLE-Link, alle 2,5 s)
  async function holeStatus() {
    try {
      const r = await fetch("/mal/status");
      const t = (await r.text()).trim();
      const an = t === "1";
      punkt.classList.toggle("ok", an);
      verbindung.textContent = an ? "Panel verbunden" : "Panel nicht verbunden (Bild wird gesendet, sobald es da ist)";
    } catch (e) {
      punkt.classList.remove("ok");
      verbindung.textContent = "Ger\u00e4t nicht erreichbar";
    }
  }
  holeStatus();
  setInterval(holeStatus, 2500);

  malen();
})();
</script>
</body>
</html>
)MALPAGE";

static constexpr size_t MALMODUS_HTML_SIZE = sizeof(MALMODUS_HTML) - 1;
