#pragma once

// Malmodus-Seite: 32x32-Pixel selbst malen, mehrere Bilder als Animation
// anlegen und ans Panel schicken. Wird vom idotmatrix-Component unter /mal
// ausgeliefert (siehe handleRequest). Reines HTML/CSS/JS, keine externen
// Abhaengigkeiten, laeuft offline am Geraet.
//
// Geisterbilder (Onion Skin) wie in Piskel: voriges und naechstes Bild werden
// zu einem Umriss verschmolzen und mit 25 % Deckkraft unter dem aktuellen Bild
// gezeichnet (Piskel: OnionSkinRenderer mischt beide Nachbarn, CSS 0.2).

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
  header .innen { max-width: 600px; margin: 0 auto; display: flex; align-items: baseline; gap: 12px; }
  header h1 { margin: 0; font-size: 21px; }
  header a { color: #9da7b3; font-size: 14px; }
  main { max-width: 600px; margin: 0 auto; padding: 16px 16px 48px; }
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
  input[type=range] { width: 130px; accent-color: var(--gruen); }
  .fps { font-size: 14px; color: var(--grau); min-width: 82px; }
  .streifen {
    display: flex;
    flex-wrap: wrap;
    gap: 8px;
    justify-content: center;
    margin-top: 14px;
  }
  .bild {
    padding: 3px;
    border-radius: 8px;
    border: 2px solid var(--linie);
    background: #fff;
    cursor: pointer;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 1px;
  }
  .bild canvas {
    width: 44px;
    height: 44px;
    border-radius: 4px;
    cursor: pointer;
  }
  .bild span { font-size: 11px; color: var(--grau); line-height: 1.1; }
  .bild.aktiv { border-color: var(--gruen); box-shadow: 0 0 0 1px var(--gruen); }
  .bild.aktiv span { color: var(--gruen-dunkel); font-weight: 600; }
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
      <button id="leeren" title="Aktuelles Bild leeren">Leeren</button>
    </div>

    <div class="zeile farben" id="farben"></div>

    <div class="zeile tools">
      <button id="vorlage-herz" title="Herz ins aktuelle Bild">Herz</button>
      <button id="vorlage-smiley" title="Smiley ins aktuelle Bild">Smiley</button>
    </div>

    <div class="zeile tools">
      <button id="play" title="Alle Bilder als Animation zeigen">&#9654; Abspielen</button>
      <input id="fps" type="range" min="1" max="20" value="8" aria-label="Bilder pro Sekunde">
      <span class="fps" id="fps-anzeige">8 Bilder/s</span>
    </div>

    <div class="streifen" id="streifen"></div>

    <div class="zeile tools">
      <button id="neu" title="Leeres Bild dahinter einf&uuml;gen">+ Neues Bild</button>
      <button id="kopie" title="Aktuelles Bild als n&auml;chstes Bild kopieren">Bild kopieren</button>
      <button id="weg" title="Aktuelles Bild l&ouml;schen">Bild l&ouml;schen</button>
      <button id="geister" class="aktiv" title="Voriges und n&auml;chstes Bild blass einblenden (Onion Skin)">Geisterbilder</button>
    </div>

    <div class="status">
      <span class="punkt" id="punkt"></span>
      <span id="verbindung">Verbinde &hellip;</span>
      <span class="melde" id="melde"></span>
    </div>
    <p class="hinweis">Bild antippen wechselt das Bild. <b>Geisterbilder</b> zeigen das vorige und das n&auml;chste Bild
      blass darunter &ndash; wie die Zwiebelhaut (Onion Skin) in Piskel. Bis zu 16 Bilder, 1&ndash;20 Bilder/s.</p>
  </div>
</main>
<script>
(() => {
  const N = 32, PIX = N * N, MAXF = 16;
  const brett = document.getElementById("brett");
  const ctx = brett.getContext("2d");
  const punkt = document.getElementById("punkt");
  const verbindung = document.getElementById("verbindung");
  const melde = document.getElementById("melde");
  const streifen = document.getElementById("streifen");
  const knopfPlay = document.getElementById("play");
  const schieberFps = document.getElementById("fps");
  const anzeigeFps = document.getElementById("fps-anzeige");
  const knopfGeister = document.getElementById("geister");

  let frames = [new Uint8Array(PIX)];   // je Bild 1024 Pixel (0 = aus, 1 = an)
  let cur = 0;
  let farbe = "#ffffff";
  let werkzeug = "stift";
  let zieht = false;
  let letzteZelle = null;
  let undo = [];
  let sendeTimer = null;
  let dirty = new Set([0]);
  let fps = 8;
  let playing = false;
  let geister = true;
  let vorschauIdx = 0;
  let vorschauTimer = null;

  function farbeRgb(hex) {
    const n = parseInt(hex.slice(1), 16);
    return [(n >> 16) & 255, (n >> 8) & 255, n & 255];
  }

  function zeichnePixel(f, alpha) {
    ctx.globalAlpha = alpha;
    ctx.fillStyle = farbe;
    for (let y = 0; y < N; y++) {
      for (let x = 0; x < N; x++) {
        if (f[y * N + x]) ctx.fillRect(x, y, 1, 1);
      }
    }
    ctx.globalAlpha = 1;
  }

  function malen() {
    ctx.fillStyle = "#111";
    ctx.fillRect(0, 0, N, N);
    if (playing) {
      zeichnePixel(frames[vorschauIdx], 1);
      return;
    }
    if (geister) {
      // Voriges und naechstes Bild zu einem Geisterbild verschmolzen (wie Piskel)
      const vor = cur > 0 ? frames[cur - 1] : null;
      const nach = cur + 1 < frames.length ? frames[cur + 1] : null;
      if (vor || nach) {
        const ghost = new Uint8Array(PIX);
        for (let p = 0; p < PIX; p++) ghost[p] = (vor && vor[p]) || (nach && nach[p]) ? 1 : 0;
        zeichnePixel(ghost, 0.25);
      }
    }
    zeichnePixel(frames[cur], 1);
  }

  function zelleAusEreignis(e) {
    const r = brett.getBoundingClientRect();
    const x = Math.floor((e.clientX - r.left) / r.width * N);
    const y = Math.floor((e.clientY - r.top) / r.height * N);
    if (x < 0 || x >= N || y < 0 || y >= N) return null;
    return [x, y];
  }

  function merken() {
    undo.push({ frames: frames.map((f) => f.slice()), cur: cur });
    if (undo.length > 20) undo.shift();
    document.getElementById("r-undo").disabled = false;
  }

  function linie(f, a, b, wert) {
    let [x0, y0] = a, [x1, y1] = b;
    const dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0);
    const sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    let fehler = dx + dy;
    for (;;) {
      f[y0 * N + x0] = wert;
      if (x0 === x1 && y0 === y1) break;
      const e2 = 2 * fehler;
      if (e2 >= dy) { fehler += dy; x0 += sx; }
      if (e2 <= dx) { fehler += dx; y0 += sy; }
    }
  }

  function fuelle(f, x, y) {
    const alt = f[y * N + x];
    const neu = werkzeug === "radierer" ? 0 : 1;
    if (alt === neu) return false;
    const stapel = [y * N + x];
    while (stapel.length) {
      const i = stapel.pop();
      if (f[i] !== alt) continue;
      f[i] = neu;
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
    const f = frames[cur];
    if (letzteZelle) linie(f, letzteZelle, z, wert); else f[z[1] * N + z[0]] = wert;
    letzteZelle = z;
    malen();
  }

  brett.addEventListener("pointerdown", (e) => {
    if (playing) abspielen(false);
    brett.setPointerCapture(e.pointerId);
    zieht = true;
    letzteZelle = null;
    merken();
    const z = zelleAusEreignis(e);
    if (z && werkzeug === "eimer") {
      if (fuelle(frames[cur], z[0], z[1])) { malen(); bildGeaendert(); } else { undo.pop(); }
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
    if (werkzeug !== "eimer") bildGeaendert();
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
    const s = undo.pop();
    frames = s.frames;
    cur = Math.min(s.cur, frames.length - 1);
    document.getElementById("r-undo").disabled = undo.length === 0;
    alleDirty();
    speichern();
    malen();
    zeichneStreifen();
    sendeSpaeter();
  };
  document.getElementById("leeren").onclick = () => {
    merken();
    frames[cur] = new Uint8Array(PIX);
    bildGeaendert();
  };

  // Farbpalette: helle Toene, damit es auf dem dunklen Panel leuchtet
  const palettenFarben = ["#ffffff", "#ff3b30", "#ff9500", "#ffd60a", "#34c759", "#00e5ff", "#0a84ff", "#bf5af2"];
  const farbenBox = document.getElementById("farben");
  function waehleFarbe(hex) {
    farbe = hex;
    document.querySelectorAll(".farbe").forEach((b) => b.classList.toggle("aktiv", b.dataset.farbe === hex));
    speichern();
    malen();
    zeichneStreifen();
    sendeSpaeter();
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

  // Vorlagen (ins aktuelle Bild)
  function setzeVorlage(nr) {
    merken();
    const f = new Uint8Array(PIX);
    if (nr === 1) {
      // Herz: (x^2+y^2-1)^3 - x^2*y^3 <= 0
      for (let y = 0; y < N; y++) {
        for (let x = 0; x < N; x++) {
          const nx = (x - 15.5) / 11.5, ny = (15.5 - y) / 11.5;
          const h = Math.pow(nx * nx + ny * ny - 1, 3) - nx * nx * ny * ny * ny;
          if (h <= 0) f[y * N + x] = 1;
        }
      }
    } else {
      // Smiley: Ring, Augen, Mund
      const setz = (x, y) => { if (x >= 0 && x < N && y >= 0 && y < N) f[Math.round(y) * N + Math.round(x)] = 1; };
      for (let y = 0; y < N; y++) {
        for (let x = 0; x < N; x++) {
          const d = Math.hypot(x - 15.5, y - 15.5);
          if (d >= 12.6 && d <= 14.4) f[y * N + x] = 1;
        }
      }
      setz(9, 11); setz(10, 11); setz(9, 12); setz(10, 12);
      setz(21, 11); setz(22, 11); setz(21, 12); setz(22, 12);
      for (let a = 0.35; a <= 2.79; a += 0.03) setz(15.5 + 9.5 * Math.cos(a), 15.5 + 9.5 * Math.sin(a));
    }
    frames[cur] = f;
    bildGeaendert();
  }
  document.getElementById("vorlage-herz").onclick = () => setzeVorlage(1);
  document.getElementById("vorlage-smiley").onclick = () => setzeVorlage(2);

  // ------------------------------------------------------------------
  // Animation: Bilder verwalten, abspielen, Geisterbild
  // ------------------------------------------------------------------
  function alleDirty() {
    dirty = new Set();
    for (let i = 0; i < frames.length; i++) dirty.add(i);
  }

  function bildGeaendert() {
    dirty.add(cur);
    speichern();
    malen();
    zeichneStreifen();
    sendeSpaeter();
  }

  function zeichneBildMini(canvas, f) {
    const c = canvas.getContext("2d");
    c.fillStyle = "#111";
    c.fillRect(0, 0, N, N);
    c.fillStyle = farbe;
    for (let y = 0; y < N; y++) {
      for (let x = 0; x < N; x++) {
        if (f[y * N + x]) c.fillRect(x, y, 1, 1);
      }
    }
  }

  function zeichneStreifen() {
    streifen.innerHTML = "";
    frames.forEach((f, i) => {
      const b = document.createElement("button");
      b.className = "bild" + (i === cur ? " aktiv" : "");
      b.title = "Bild " + (i + 1);
      const c = document.createElement("canvas");
      c.width = N; c.height = N;
      const s = document.createElement("span");
      s.textContent = String(i + 1);
      b.appendChild(c);
      b.appendChild(s);
      b.onclick = () => waehleBild(i);
      streifen.appendChild(b);
      zeichneBildMini(c, f);
    });
    document.getElementById("neu").disabled = frames.length >= MAXF;
    document.getElementById("kopie").disabled = frames.length >= MAXF;
    document.getElementById("weg").disabled = frames.length <= 1;
  }

  function waehleBild(i) {
    if (i === cur && !playing) return;
    abspielen(false);
    cur = Math.max(0, Math.min(i, frames.length - 1));
    speichern();
    malen();
    zeichneStreifen();
    sendeSpaeter();   // Panel zeigt das gewaehlte Bild (play=0)
  }

  document.getElementById("neu").onclick = () => {
    if (frames.length >= MAXF) return;
    abspielen(false);
    merken();
    frames.splice(cur + 1, 0, new Uint8Array(PIX));
    cur += 1;
    alleDirty();
    speichern();
    malen();
    zeichneStreifen();
    sendeSpaeter();
  };
  document.getElementById("kopie").onclick = () => {
    if (frames.length >= MAXF) return;
    abspielen(false);
    merken();
    frames.splice(cur + 1, 0, frames[cur].slice());
    cur += 1;
    alleDirty();
    speichern();
    malen();
    zeichneStreifen();
    sendeSpaeter();
  };
  document.getElementById("weg").onclick = () => {
    if (frames.length <= 1) return;
    abspielen(false);
    merken();
    frames.splice(cur, 1);
    if (cur >= frames.length) cur = frames.length - 1;
    alleDirty();
    speichern();
    malen();
    zeichneStreifen();
    sendeSpaeter();
  };
  knopfGeister.onclick = () => {
    geister = !geister;
    knopfGeister.classList.toggle("aktiv", geister);
    malen();
    speichern();
  };

  function starteVorschau() {
    stoppeVorschau();
    vorschauIdx = cur;
    vorschauTimer = setInterval(() => {
      vorschauIdx = (vorschauIdx + 1) % frames.length;
      malen();
    }, Math.round(1000 / fps));
  }
  function stoppeVorschau() {
    if (vorschauTimer) { clearInterval(vorschauTimer); vorschauTimer = null; }
  }

  function abspielen(an) {
    if (an && frames.length < 2) return;    // fuer eine Animation braucht es zwei Bilder
    if (playing === an) return;
    playing = an;
    knopfPlay.textContent = playing ? "\u23f8 Pause" : "\u25b6 Abspielen";
    knopfPlay.classList.toggle("aktiv", playing);
    if (playing) starteVorschau(); else { stoppeVorschau(); vorschauIdx = cur; }
    malen();
    sendeSpaeter();
  }
  knopfPlay.onclick = () => abspielen(!playing);

  schieberFps.oninput = () => {
    fps = Math.max(1, Math.min(20, parseInt(schieberFps.value, 10) || 8));
    anzeigeFps.textContent = fps + " Bilder/s";
    if (playing) starteVorschau();
    speichern();
    sendeSpaeter();
  };

  // ------------------------------------------------------------------
  // Senden ans Panel
  // ------------------------------------------------------------------
  // Ein Bild (1024 Bit) -> 128 Byte -> URL-sicheres Base64 ohne Padding (171 Zeichen)
  function kodiere(f) {
    const bytes = new Uint8Array(128);
    for (let p = 0; p < PIX; p++) if (f[p]) bytes[p >> 3] |= 1 << (p & 7);
    let s = "";
    for (let i = 0; i < 128; i++) s += String.fromCharCode(bytes[i]);
    return btoa(s).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
  }
  function entpacke(text) {
    const b64 = text.replace(/-/g, "+").replace(/_/g, "/");
    const raw = atob(b64 + "=".repeat((4 - (b64.length % 4)) % 4));
    const f = new Uint8Array(PIX);
    for (let p = 0; p < PIX; p++) if ((raw.charCodeAt(p >> 3) >> (p & 7)) & 1) f[p] = 1;
    return f;
  }

  function melden(text, klasse) {
    melde.textContent = text;
    melde.className = "melde" + (klasse ? " " + klasse : "");
  }

  async function sendeJetzt() {
    if (sendeTimer) { clearTimeout(sendeTimer); sendeTimer = null; }
    const [r, g, b] = farbeRgb(farbe);
    melden("Sende \u2026", "");
    try {
      for (const i of [...dirty].sort((a, b2) => a - b2)) {
        if (i >= frames.length) { dirty.delete(i); continue; }
        const antwort = await fetch("/mal/frame?i=" + i + "&v=" + kodiere(frames[i]), { method: "POST" });
        if (!antwort.ok) throw new Error((await antwort.text()) || ("HTTP " + antwort.status));
        dirty.delete(i);
      }
      const antwort = await fetch("/mal/anim?n=" + frames.length + "&fps=" + fps +
        "&play=" + (playing ? 1 : 0) + "&i=" + (playing ? vorschauIdx : cur) +
        "&r=" + r + "&g=" + g + "&b=" + b, { method: "POST" });
      if (!antwort.ok) throw new Error((await antwort.text()) || ("HTTP " + antwort.status));
      melden(playing ? "Gesendet (spielt)" : "Gesendet", "ok");
    } catch (fehler) {
      melden("Nicht gesendet: " + fehler.message, "fehler");
    }
  }
  function sendeSpaeter() {
    if (sendeTimer) clearTimeout(sendeTimer);
    sendeTimer = setTimeout(() => { sendeTimer = null; sendeJetzt(); }, 250);
  }

  // ------------------------------------------------------------------
  // Dauer-speichern im Browser (Bilder, Tempo, Geisterbild, Farbe)
  // ------------------------------------------------------------------
  const SPEICHER = "idotmatrix.mal.v2";
  function speichern() {
    try {
      localStorage.setItem(SPEICHER, JSON.stringify({
        frames: frames.map(kodiere), fps: fps, cur: cur, geister: geister, farbe: farbe
      }));
    } catch (e) { /* privater Modus o. ae. */ }
  }
  function laden() {
    try {
      const d = JSON.parse(localStorage.getItem(SPEICHER));
      if (!d || !Array.isArray(d.frames) || !d.frames.length) return false;
      frames = d.frames.slice(0, MAXF).map(entpacke);
      cur = Math.min(Math.max(0, d.cur | 0), frames.length - 1);
      fps = Math.min(20, Math.max(1, d.fps | 0 || 8));
      geister = d.geister !== false;
      if (/^#[0-9a-fA-F]{6}$/.test(d.farbe || "")) farbe = d.farbe;
      return true;
    } catch (e) { return false; }
  }

  // Verbindungsanzeige (Panel-BLE-Link, alle 2,5 s)
  async function holeStatus() {
    try {
      const r = await fetch("/mal/status");
      const felder = (await r.text()).trim().split(/\s+/);
      const an = felder[0] === "1";
      punkt.classList.toggle("ok", an);
      let text = an ? "Panel verbunden" : "Panel nicht verbunden (Bild wird gesendet, sobald es da ist)";
      if (an && felder[1] === "1") {
        text += " \u2013 spielt " + (felder[3] || "?") + " Bilder/s (" + (+felder[2] + 1) + "/" + (felder[4] || "?") + ")";
      }
      verbindung.textContent = text;
    } catch (e) {
      punkt.classList.remove("ok");
      verbindung.textContent = "Ger\u00e4t nicht erreichbar";
    }
  }

  // Start
  const wiederhergestellt = laden();
  schieberFps.value = fps;
  anzeigeFps.textContent = fps + " Bilder/s";
  knopfGeister.classList.toggle("aktiv", geister);
  document.querySelectorAll(".farbe").forEach((b) => b.classList.toggle("aktiv", b.dataset.farbe === farbe));
  if (wiederhergestellt) alleDirty();   // gespeicherte Bilder einmal ans Panel schicken
  malen();
  zeichneStreifen();
  if (wiederhergestellt) sendeSpaeter();
  holeStatus();
  setInterval(holeStatus, 2500);
})();
</script>
</body>
</html>
)MALPAGE";

static constexpr size_t MALMODUS_HTML_SIZE = sizeof(MALMODUS_HTML) - 1;
