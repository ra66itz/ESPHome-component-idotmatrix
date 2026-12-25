#pragma once

// Panel-App: zwei Tabs auf einer Seite unter /mal (auch /app):
//   "Text"      - Text, Farbe, Anzeigemodus (klassisch / Pixel-Text 3x5),
//                 Textmodus (fest, Laufschrift, senkrecht, blinken, pulsieren),
//                 Tempo, Helligkeit  -> POST /api/text, /api/bright
//   "Animation" - 32x32-Bild malen, bis zu 16 Bilder als Animation, Geisterbild
//                 (Onion Skin) wie in Piskel -> POST /mal/frame, /mal/anim
// Zustand holt die Seite von GET /api/state (Zeilen key=value).
// Reines HTML/CSS/JS, keine externen Abhaengigkeiten, laeuft offline am Geraet.

#include <cstddef>

static const char MALMODUS_HTML[] = R"MALPAGE(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Panel-App &middot; iDotMatrix</title>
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
  header { background: #0d1117; color: #e6edf3; padding: 14px 20px 0; }
  header .innen { max-width: 600px; margin: 0 auto; }
  header .kopf { display: flex; align-items: baseline; gap: 12px; }
  header h1 { margin: 0; font-size: 21px; }
  header a { color: #9da7b3; font-size: 14px; }
  .tabs { display: flex; gap: 8px; margin-top: 14px; }
  .tab {
    flex: 1 1 0;
    font: inherit;
    font-size: 17px;
    font-weight: 600;
    padding: 13px 10px;
    border: 1px solid #30363d;
    border-bottom: 0;
    border-radius: 10px 10px 0 0;
    background: #161b22;
    color: #b6c2cf;
    cursor: pointer;
  }
  .tab:hover { background: #1f2630; color: #e6edf3; }
  .tab.aktiv { background: #fff; color: var(--text); border-color: #fff; }
  main { max-width: 600px; margin: 0 auto; padding: 16px 16px 48px; }
  .karte {
    background: var(--karte);
    border: 1px solid var(--linie);
    border-radius: 10px;
    padding: 16px;
  }
  .effekte { display: flex; flex-wrap: wrap; gap: 8px; }
  .effekt {
    font-size: 14px;
    padding: 8px 13px;
    border-radius: 999px;
    border: 1px solid var(--linie);
    background: #f6f8fa;
    color: var(--text);
    cursor: pointer;
  }
  .effekt:hover { border-color: #afb8c1; }
  .effekt.aktiv { background: var(--gruen); border-color: var(--gruen-dunkel); color: #fff; font-weight: 600; }
  .effekt.gesperrt { opacity: 0.35; cursor: not-allowed; }
  .mehr { margin: 6px 0 14px; border: 1px solid var(--linie); border-radius: 8px; padding: 10px 12px; background: #f6f8fa; }
  .mehr summary { cursor: pointer; font-size: 14px; font-weight: 600; }
  .mehr[open] summary { margin-bottom: 10px; }
  .mehr .feld { margin-bottom: 10px; }
  .versteckt { display: none; }
  .feld { margin-bottom: 14px; }
  .feld label.titel { display: block; font-size: 13px; color: var(--grau); margin-bottom: 4px; }
  textarea, select {
    width: 100%;
    font: inherit;
    font-size: 15px;
    padding: 8px 10px;
    border: 1px solid var(--linie);
    border-radius: 6px;
    background: #fff;
    color: var(--text);
  }
  textarea { resize: vertical; min-height: 58px; }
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
  .farbe {
    width: 28px; height: 28px;
    padding: 0;
    border-radius: 50%;
    border: 2px solid #d0d7de;
  }
  .farbe.aktiv { border-color: #1f2328; box-shadow: 0 0 0 2px #fff, 0 0 0 4px var(--gruen); }
  input[type=color] { width: 34px; height: 30px; padding: 0; border: 1px solid var(--linie); border-radius: 6px; background: #fff; }
  input[type=range] { width: 100%; accent-color: var(--gruen); }
  .regler { display: flex; align-items: center; gap: 10px; }
  .regler span { min-width: 82px; font-size: 14px; color: var(--grau); text-align: right; }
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
    flex-wrap: wrap;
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
  .chips { display: flex; flex-wrap: wrap; gap: 6px; margin-top: 12px; }
  .chip {
    font-size: 12px;
    padding: 3px 9px;
    border-radius: 999px;
    background: #eef1f4;
    color: #424a53;
    border: 1px solid var(--linie);
  }
  .chip.an { background: #dafbe1; border-color: #aceebb; color: var(--gruen-dunkel); }
  option:disabled { color: #9aa2ab; }
  .hinweis { font-size: 13px; color: var(--grau); margin: 10px 0 0; text-align: center; }
  .fps { font-size: 14px; color: var(--grau); min-width: 82px; }
</style>
</head>
<body>
<header>
  <div class="innen">
    <div class="kopf">
      <h1>Panel</h1>
      <a href="/pixelmaler" title="Pixelmaler auf der echten Hardware testen">Pixelmaler</a>
      <a href="/scratch" title="Mit Scratch das Display steuern">Scratch</a>
    </div>
    <div class="tabs" role="tablist">
      <button class="tab aktiv" id="tab-text" role="tab">Text</button>
      <button class="tab" id="tab-anim" role="tab" title="Malen &amp; Animation">Malen</button>
    </div>
  </div>
</header>
<main>
  <div class="karte">

    <!-- ===================== Tab Text ===================== -->
    <div id="panel-text">
      <div class="feld">
        <label class="titel" for="eingabe">Text</label>
        <textarea id="eingabe" maxlength="200" placeholder="Text eingeben &hellip;" autocomplete="off"></textarea>
      </div>

      <div class="feld">
        <label class="titel">Farbe</label>
        <div class="zeile" id="farben-text" style="margin-top:0;justify-content:center"></div>
      </div>

      <div class="feld">
        <label class="titel" for="render">Anzeigemodus</label>
        <select id="render">
          <option value="0">Klassisch (Panel-Text, gro&szlig;e Schrift)</option>
          <option value="1">Pixel-Text (3&times;5, kleine Schrift)</option>
        </select>
      </div>

      <div class="feld">
        <label class="titel">Schrifteffekt</label>
        <div class="effekte" id="effekte" role="radiogroup" aria-label="Schrifteffekt"></div>
        <select id="tmode" class="versteckt" aria-hidden="true">
          <option value="0">Feststehend</option>
          <option value="1">Laufschrift (rechts &rarr; links)</option>
          <option value="2">Laufschrift r&uuml;ckw&auml;rts</option>
          <option value="3">Senkrecht hoch</option>
          <option value="4">Senkrecht runter</option>
          <option value="5">Blinken</option>
          <option value="6">Pulsieren</option>
          <option value="7">Tetris (nur klassisch)</option>
          <option value="8">F&uuml;llen (nur klassisch)</option>
          <option value="9">Federn (nur Pixel-Text)</option>
          <option value="10">Entschl&uuml;sseln (nur Pixel-Text)</option>
          <option value="11">Welle (nur Pixel-Text)</option>
        </select>
        <p class="hinweis" style="text-align:left; margin-top:6px" id="tmode-hinweis"></p>
      </div>

      <div class="feld">
        <label class="titel" for="speed">Tempo</label>
        <div class="regler">
          <input id="speed" type="range" min="0" max="100" value="70">
          <span id="speed-anzeige">70</span>
        </div>
      </div>

      <div class="feld">
        <label class="titel" for="bright">Helligkeit</label>
        <div class="regler">
          <input id="bright" type="range" min="5" max="100" value="100">
          <span id="bright-anzeige">100 %</span>
        </div>
      </div>

      <details class="mehr">
        <summary>Ger&auml;t &amp; klassischer Text</summary>
        <div class="feld">
          <label class="titel" for="font">Schriftart (nur klassisch)</label>
          <select id="font">
            <option value="0">Standard</option><option value="1">Fett</option><option value="2">Arcade</option>
            <option value="3">Schmal</option><option value="4">Tiny5</option>
          </select>
        </div>
        <div class="feld">
          <label class="titel" for="size">Schriftgr&ouml;&szlig;e (nur klassisch)</label>
          <select id="size">
            <option value="0">Klein (8&times;16)</option><option value="1">Gro&szlig; (16&times;32)</option>
          </select>
        </div>
        <div class="feld">
          <label class="titel" for="cmode">Farbmodus (nur klassisch)</label>
          <select id="cmode">
            <option value="0">Wei&szlig;</option><option value="1">Eigene Farbe</option>
            <option value="2">Regenbogen</option><option value="3">Regenbogen 2</option>
            <option value="4">Regenbogen 3</option><option value="5">Regenbogen 4</option>
          </select>
        </div>
        <div class="feld">
          <label class="titel">Bildschirm</label>
          <div class="zeile" style="margin-top:0">
            <button id="screen" type="button">Bildschirm aus</button>
          </div>
        </div>
        <div class="feld">
          <label class="titel" for="mac">Panel-Adresse (BLE-MAC)</label>
          <div class="zeile" style="margin-top:0">
            <input id="mac" type="text" maxlength="17" placeholder="AA:BB:CC:DD:EE:FF" autocomplete="off"
              style="flex:1 1 180px; font:inherit; font-size:15px; padding:8px 10px; border:1px solid var(--linie); border-radius:6px">
            <button id="mac-senden" type="button">Speichern</button>
          </div>
        </div>
      </details>

      <div class="zeile tools">
        <button id="text-zeigen" class="aktiv">Anzeigen</button>
      </div>
    </div>

    <!-- ===================== Tab Animation ===================== -->
    <div id="panel-anim" class="versteckt">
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

      <div class="zeile" id="farben" style="justify-content:center"></div>

      <div class="zeile tools">
        <button id="vorlage-herz" title="Herz ins aktuelle Bild">Herz</button>
        <button id="vorlage-smiley" title="Smiley ins aktuelle Bild">Smiley</button>
      </div>

      <div class="zeile tools">
        <button id="play" title="Alle Bilder als Animation zeigen">&#9654; Abspielen</button>
        <input id="fps" type="range" min="1" max="20" value="8" style="width:130px" aria-label="Bilder pro Sekunde">
        <span class="fps" id="fps-anzeige">8 Bilder/s</span>
      </div>

      <div class="streifen" id="streifen"></div>

      <div class="zeile tools">
        <button id="neu" title="Leeres Bild dahinter einf&uuml;gen">+ Neues Bild</button>
        <button id="kopie" title="Aktuelles Bild als n&auml;chstes Bild kopieren">Bild kopieren</button>
        <button id="weg" title="Aktuelles Bild l&ouml;schen">Bild l&ouml;schen</button>
        <button id="geister" class="aktiv" title="Voriges und n&auml;chstes Bild blass einblenden (Onion Skin)">Geisterbilder</button>
      </div>

      <p class="hinweis" id="anim-hinweis"></p>
    </div>

    <div class="chips" aria-live="polite">
      <span class="chip" id="chip-geraet">Ger&auml;t: ?</span>
      <span class="chip" id="chip-modus">Anzeige: ?</span>
      <span class="chip" id="chip-lauf">Zustand: ?</span>
    </div>

    <div class="status">
      <span class="punkt" id="punkt"></span>
      <span id="verbindung">Verbinde &hellip;</span>
      <span class="melde" id="melde"></span>
    </div>
  </div>
</main>
<script>
(() => {
  const N = 32, PIX = N * N, MAXF = 16;
  const $ = (id) => document.getElementById(id);
  const brett = $("brett");
  const ctx = brett.getContext("2d");
  const punkt = $("punkt");
  const verbindung = $("verbindung");
  const melde = $("melde");
  const streifen = $("streifen");
  const knopfPlay = $("play");
  const schieberFps = $("fps");
  const anzeigeFps = $("fps-anzeige");
  const knopfGeister = $("geister");
  const eingabe = $("eingabe");
  const selRender = $("render");
  const selMode = $("tmode");
  const schieberSpeed = $("speed");
  const anzeigeSpeed = $("speed-anzeige");
  const schieberBright = $("bright");
  const anzeigeBright = $("bright-anzeige");
  const selFont = $("font");
  const selSize = $("size");
  const selCmode = $("cmode");
  const knopfScreen = $("screen");
  const feldMac = $("mac");

  // ---------- gemeinsamer Zustand ----------
  let farbe = "#ffffff";
  let sendeTimer = null;
  let textTimer = null;
  let dirty = new Set([0]);
  let formGefuellt = false;
  let hatGespeichert = false;

  // ---------- Animation ----------
  let frames = [new Uint8Array(PIX)];
  let cur = 0;
  let werkzeug = "stift";
  let zieht = false;
  let letzteZelle = null;
  let undo = [];
  let fps = 8;
  let playing = false;
  let geister = true;
  let vorschauIdx = 0;
  let vorschauTimer = null;

  // ---------- Tabs ----------
  function zeigeTab(an) {
    const textAktiv = an === "text";
    $("tab-text").classList.toggle("aktiv", textAktiv);
    $("tab-anim").classList.toggle("aktiv", !textAktiv);
    $("panel-text").classList.toggle("versteckt", !textAktiv);
    $("panel-anim").classList.toggle("versteckt", textAktiv);
  }
  $("tab-text").onclick = () => zeigeTab("text");
  $("tab-anim").onclick = () => zeigeTab("anim");

  // ---------- Schrifteffekt-Knoepfe (sichtbar statt Auswahlliste) ----------
  const EFFEKTE = [
    { v: 0, n: "Feststehend" }, { v: 1, n: "Laufschrift \u2192 links" }, { v: 2, n: "Laufschrift \u2192 rechts" },
    { v: 3, n: "Senkrecht hoch" }, { v: 4, n: "Senkrecht runter" }, { v: 5, n: "Blinken" },
    { v: 6, n: "Pulsieren" }, { v: 7, n: "Tetris" }, { v: 8, n: "F\u00fcllen" },
    { v: 9, n: "Federn" }, { v: 10, n: "Entschl\u00fcsseln" }, { v: 11, n: "Welle" }
  ];
  const effekteBox = $("effekte");
  EFFEKTE.forEach((e) => {
    const b = document.createElement("button");
    b.type = "button";
    b.className = "effekt";
    b.textContent = e.n;
    b.dataset.v = String(e.v);
    b.setAttribute("role", "radio");
    b.onclick = () => {
      if (selMode.options[e.v].disabled) return;
      selMode.value = String(e.v);
      selMode.dispatchEvent(new Event("change"));
    };
    effekteBox.appendChild(b);
  });
  function effekteAnzeigen() {
    effekteBox.querySelectorAll(".effekt").forEach((b) => {
      const v = +b.dataset.v;
      const gesperrt = selMode.options[v].disabled;
      const an = !gesperrt && String(v) === selMode.value;
      b.classList.toggle("aktiv", an);
      b.classList.toggle("gesperrt", gesperrt);
      b.setAttribute("aria-checked", an ? "true" : "false");
      b.title = gesperrt ? "Im gew\u00e4hlten Anzeigemodus nicht verf\u00fcgbar" : "";
    });
  }

  function farbeRgb(hex) {
    const n = parseInt(hex.slice(1), 16);
    return [(n >> 16) & 255, (n >> 8) & 255, n & 255];
  }

  function melden(text, klasse) {
    melde.textContent = text;
    melde.className = "melde" + (klasse ? " " + klasse : "");
  }

  // ---------- Farbpalette (gleiche Farbe fuer Text und Animation) ----------
  const palettenFarben = ["#ffffff", "#ff3b30", "#ff9500", "#ffd60a", "#34c759", "#00e5ff", "#0a84ff", "#bf5af2"];
  function baueFarben(box) {
    palettenFarben.forEach((hex) => {
      const b = document.createElement("button");
      b.className = "farbe";
      b.style.background = hex;
      b.dataset.farbe = hex;
      b.title = hex;
      b.onclick = () => waehleFarbe(hex);
      box.appendChild(b);
    });
    const eigenes = document.createElement("input");
    eigenes.type = "color";
    eigenes.value = "#ffffff";
    eigenes.title = "Eigene Farbe";
    eigenes.addEventListener("change", () => waehleFarbe(eigenes.value));
    box.appendChild(eigenes);
  }
  baueFarben($("farben"));
  baueFarben($("farben-text"));

  function waehleFarbe(hex) {
    farbe = hex;
    document.querySelectorAll(".farbe").forEach((b) => b.classList.toggle("aktiv", b.dataset.farbe === hex));
    speichern();
    if (!$("panel-anim").classList.contains("versteckt")) {
      malen();
      zeichneStreifen();
    }
    sendeSpaeter();
  }

  // ---------- Text-Tab ----------
  function ausModeHinweis() {
    const pixel = selRender.value === "1";
    [7, 8].forEach((i) => { selMode.options[i].disabled = pixel; });
    [9, 10, 11].forEach((i) => { selMode.options[i].disabled = !pixel; });
    const v = parseInt(selMode.value, 10);
    if ((pixel && (v === 7 || v === 8)) || (!pixel && v >= 9)) selMode.value = "0";
    $("tmode-hinweis").textContent = pixel
      ? "Pixel-Text (3\u00d75): Laufschrift, r\u00fcckw\u00e4rts, senkrecht, Blinken, Pulsieren sowie Federn, Entschl\u00fcsseln und Welle (nach Ideen der MIT-lizenzierten ASCII-Sammlung ascii-magic-art) \u2013 zeichnet das Ger\u00e4t Bild f\u00fcr Bild. Tetris/F\u00fcllen und Schriftart/-gr\u00f6\u00dfe gehen nur klassisch."
      : "Klassisch: alle neun Textmodi (auch Tetris/F\u00fcllen) macht das Panel selbst. Tempo und Farbe wirken.";
    effekteAnzeigen();
  }

  function textSendeSpaeter() {
    if (textTimer) clearTimeout(textTimer);
    textTimer = setTimeout(() => { textTimer = null; sendeJetzt(); }, 350);
  }
  eingabe.addEventListener("input", () => { speichern(); textSendeSpaeter(); });
  selRender.addEventListener("change", () => { ausModeHinweis(); speichern(); textSendeSpaeter(); });
  selMode.addEventListener("change", () => { speichern(); textSendeSpaeter(); effekteAnzeigen(); });
  schieberSpeed.addEventListener("input", () => {
    anzeigeSpeed.textContent = schieberSpeed.value;
    speichern();
    textSendeSpaeter();
  });
  schieberBright.addEventListener("input", () => {
    const v = parseInt(schieberBright.value, 10) || 100;
    anzeigeBright.textContent = v + " %";
    speichern();
    fetch("/api/bright?b=" + v, { method: "POST" }).catch(() => {});
  });
  $("text-zeigen").onclick = () => sendeJetzt();

  // ---------- Geraet & klassischer Text (Ersatz fuer die ESPHome-Seite) ----------
  function stilSenden() {
    fetch("/api/style?font=" + selFont.value + "&size=" + selSize.value, { method: "POST" })
      .then((a) => { if (!a.ok) throw new Error("HTTP " + a.status); melden("Gesendet", "ok"); })
      .catch((f) => melden("Nicht gesendet: " + f.message, "fehler"));
  }
  selFont.addEventListener("change", stilSenden);
  selSize.addEventListener("change", stilSenden);
  knopfScreen.addEventListener("click", () => {
    const an = knopfScreen.dataset.an === "1" ? "0" : "1";
    fetch("/api/screen?on=" + an, { method: "POST" })
      .then((a) => { if (!a.ok) throw new Error("HTTP " + a.status); holeStatus(); })
      .catch((f) => melden("Nicht gesendet: " + f.message, "fehler"));
  });
  $("mac-senden").addEventListener("click", () => {
    const mac = feldMac.value.trim();
    if (!/^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$/.test(mac)) {
      melden("Adresse muss wie AA:BB:CC:DD:EE:FF aussehen", "fehler");
      return;
    }
    fetch("/api/panel?mac=" + encodeURIComponent(mac), { method: "POST" })
      .then((a) => { if (!a.ok) throw new Error("HTTP " + a.status); melden("Adresse gespeichert", "ok"); })
      .catch((f) => melden("Nicht gesendet: " + f.message, "fehler"));
  });

  // ---------- Animation: Zeichnen ----------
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
      // Voriges und naechstes Bild zu einem Geist verschmolzen (wie Piskel)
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
    $("r-undo").disabled = false;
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
    $("t-stift").classList.toggle("aktiv", w === "stift");
    $("t-radierer").classList.toggle("aktiv", w === "radierer");
    $("t-eimer").classList.toggle("aktiv", w === "eimer");
  }
  $("t-stift").onclick = () => waehleWerkzeug("stift");
  $("t-radierer").onclick = () => waehleWerkzeug("radierer");
  $("t-eimer").onclick = () => waehleWerkzeug("eimer");

  $("r-undo").onclick = () => {
    if (!undo.length) return;
    const s = undo.pop();
    frames = s.frames;
    cur = Math.min(s.cur, frames.length - 1);
    $("r-undo").disabled = undo.length === 0;
    alleDirty();
    speichern();
    malen();
    zeichneStreifen();
    sendeSpaeter();
  };
  $("leeren").onclick = () => {
    merken();
    frames[cur] = new Uint8Array(PIX);
    bildGeaendert();
  };

  // Vorlagen (ins aktuelle Bild)
  function setzeVorlage(nr) {
    merken();
    const f = new Uint8Array(PIX);
    if (nr === 1) {
      for (let y = 0; y < N; y++) {
        for (let x = 0; x < N; x++) {
          const nx = (x - 15.5) / 11.5, ny = (15.5 - y) / 11.5;
          const h = Math.pow(nx * nx + ny * ny - 1, 3) - nx * nx * ny * ny * ny;
          if (h <= 0) f[y * N + x] = 1;
        }
      }
    } else {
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
  $("vorlage-herz").onclick = () => setzeVorlage(1);
  $("vorlage-smiley").onclick = () => setzeVorlage(2);

  // ---------- Animation: Bilder verwalten ----------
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
    $("neu").disabled = frames.length >= MAXF;
    $("kopie").disabled = frames.length >= MAXF;
    $("weg").disabled = frames.length <= 1;
    const wenig = frames.length < 2;
    knopfPlay.disabled = wenig;
    schieberFps.disabled = wenig;
    knopfGeister.disabled = wenig;
    $("anim-hinweis").textContent = wenig
      ? "Erst mit \u201e+ Neues Bild\u201c entsteht ein zweites Bild \u2013 dann gibt es Abspielen, Tempo und Geisterbilder."
      : "Bild antippen wechselt das Bild. Geisterbilder zeigen das vorige/n\u00e4chste Bild blass darunter (Onion Skin wie in Piskel). 1\u201320 Bilder/s.";
  }

  function waehleBild(i) {
    if (i === cur && !playing) return;
    abspielen(false);
    cur = Math.max(0, Math.min(i, frames.length - 1));
    speichern();
    malen();
    zeichneStreifen();
    sendeSpaeter();
  }

  $("neu").onclick = () => {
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
  $("kopie").onclick = () => {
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
  $("weg").onclick = () => {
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
    if (an && frames.length < 2) return;
    if (playing === an) return;
    playing = an;
    knopfPlay.textContent = playing ? "\u23f8 Pause" : "\u25b6 Abspielen";
    knopfPlay.classList.toggle("aktiv", playing);
    if (playing) starteVorschau(); else { stoppeVorschau(); vorschauIdx = cur; }
    malen();
    sendeSpaeter();
  }
  knopfPlay.onclick = () => abspielen(!playing);

  schieberFps.addEventListener("input", () => {
    fps = Math.max(1, Math.min(20, parseInt(schieberFps.value, 10) || 8));
    anzeigeFps.textContent = fps + " Bilder/s";
    if (playing) starteVorschau();
    speichern();
    sendeSpaeter();
  });

  // ---------- Senden ----------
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

  // Je nach sichtbarem Tab: Text-Einstellungen oder Animationsbilder schicken
  async function sendeJetzt() {
    if (sendeTimer) { clearTimeout(sendeTimer); sendeTimer = null; }
    if (textTimer) { clearTimeout(textTimer); textTimer = null; }
    const [r, g, b] = farbeRgb(farbe);
    melden("Sende \u2026", "");
    try {
      if (!$("panel-text").classList.contains("versteckt")) {
        const antwort = await fetch("/api/text?t=" + encodeURIComponent(eingabe.value) +
          "&render=" + selRender.value + "&mode=" + selMode.value + "&speed=" + schieberSpeed.value +
          "&r=" + r + "&g=" + g + "&b=" + b + "&cmode=" + selCmode.value, { method: "POST" });
        if (!antwort.ok) throw new Error((await antwort.text()) || ("HTTP " + antwort.status));
        melden("Gesendet", "ok");
        holeStatus();
        return;
      }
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
      holeStatus();
    } catch (fehler) {
      melden("Nicht gesendet: " + fehler.message, "fehler");
    }
  }
  function sendeSpaeter() {
    if (sendeTimer) clearTimeout(sendeTimer);
    sendeTimer = setTimeout(() => { sendeTimer = null; sendeJetzt(); }, 250);
  }

  // ---------- Dauer-speichern im Browser ----------
  const SPEICHER = "idotmatrix.app.v3";
  function speichern() {
    try {
      localStorage.setItem(SPEICHER, JSON.stringify({
        frames: frames.map(kodiere), fps: fps, cur: cur, geister: geister, farbe: farbe,
        text: eingabe.value, render: selRender.value, mode: selMode.value, speed: schieberSpeed.value
      }));
    } catch (e) { /* privater Modus o. ae. */ }
  }
  function laden() {
    try {
      const d = JSON.parse(localStorage.getItem(SPEICHER));
      if (!d) return false;
      if (Array.isArray(d.frames) && d.frames.length) {
        frames = d.frames.slice(0, MAXF).map(entpacke);
        cur = Math.min(Math.max(0, d.cur | 0), frames.length - 1);
      }
      fps = Math.min(20, Math.max(1, d.fps | 0 || 8));
      geister = d.geister !== false;
      if (/^#[0-9a-fA-F]{6}$/.test(d.farbe || "")) farbe = d.farbe;
      if (typeof d.text === "string") eingabe.value = d.text;
      if (d.render === "0" || d.render === "1") selRender.value = d.render;
      if (d.mode !== undefined && +d.mode >= 0 && +d.mode <= 8) selMode.value = String(+d.mode);
      if (d.speed !== undefined) schieberSpeed.value = String(Math.max(0, Math.min(100, +d.speed || 0)));
      return true;
    } catch (e) { return false; }
  }

  // ---------- Zustand vom Geraet ----------
  async function holeStatus() {
    try {
      const r = await fetch("/api/state");
      const z = {};
      (await r.text()).split("\n").forEach((zeile) => {
        const i = zeile.indexOf("=");
        if (i > 0) z[zeile.slice(0, i)] = zeile.slice(i + 1);
      });
      const an = z.conn === "1";
      punkt.classList.toggle("ok", an);
      let text = an ? "Panel verbunden" : "Panel nicht verbunden (wird gesendet, sobald es da ist)";
      if (an && z.play === "1") {
        text += " \u2013 spielt " + (z.fps || "?") + " Bilder/s (" + (+z.idx + 1) + "/" + (z.frames || "?") + ")";
      }
      verbindung.textContent = text;
      // Zustands-Chips: welches Gerät, welcher Anzeigemodus, was läuft gerade
      const chipG = $("chip-geraet");
      chipG.textContent = "Gerät: " + (z.kind === "pixel" || z.kind === "ipixel" ? "iPixel" : "iDotMatrix") +
        " " + (+z.w || 32) + "\u00d7" + (+z.h || 32);
      chipG.classList.toggle("an", an);
      const chipM = $("chip-modus");
      chipM.textContent = "Anzeigemodus: " + (z.render === "1" ? "Pixel-Text 3\u00d75" : "Klassisch");
      const chipL = $("chip-lauf");
      if (!an) {
        chipL.textContent = "nicht verbunden \u2013 wird beim Verbinden gesendet";
        chipL.classList.remove("an");
      } else if (z.play === "1") {
        chipL.textContent = "Animation spielt: " + (z.fps || "?") + " Bilder/s, Bild " + (+z.idx + 1) + "/" + (z.frames || "?");
        chipL.classList.add("an");
      } else if (z.show === "anim") {
        chipL.textContent = "zeigt: Animation (Bild " + (+z.idx + 1) + ")";
        chipL.classList.add("an");
      } else {
        chipL.textContent = "zeigt: Text";
        chipL.classList.add("an");
      }
      if (!formGefuellt) {
        formGefuellt = true;
        if (!hatGespeichert) {
          if (typeof z.text === "string") eingabe.value = z.text;
          if (z.render === "0" || z.render === "1") selRender.value = z.render;
          if (z.render === "1" && +z.fx > 0) selMode.value = String(8 + +z.fx);
          else if (z.mode !== undefined) selMode.value = String(+z.mode);
          if (z.speed !== undefined) schieberSpeed.value = String(+z.speed);
          anzeigeSpeed.textContent = schieberSpeed.value;
          ausModeHinweis();
        }
        if (z.bright !== undefined) {
          schieberBright.value = String(Math.max(5, Math.min(100, +z.bright || 100)));
          anzeigeBright.textContent = schieberBright.value + " %";
        }
        if (z.font !== undefined) selFont.value = String(+z.font);
        if (z.size !== undefined) selSize.value = String(+z.size);
        if (z.cmode !== undefined) selCmode.value = String(+z.cmode);
        if (typeof z.mac === "string") feldMac.value = z.mac;
      }
      const bildAn = z.screen !== "0";
      knopfScreen.dataset.an = bildAn ? "1" : "0";
      knopfScreen.textContent = bildAn ? "Bildschirm aus" : "Bildschirm an";
      knopfScreen.classList.toggle("aktiv", bildAn);
    } catch (e) {
      punkt.classList.remove("ok");
      verbindung.textContent = "Ger\u00e4t nicht erreichbar";
    }
  }

  // ---------- Start ----------
  hatGespeichert = laden();
  schieberFps.value = fps;
  anzeigeFps.textContent = fps + " Bilder/s";
  anzeigeSpeed.textContent = schieberSpeed.value;
  ausModeHinweis();
  knopfGeister.classList.toggle("aktiv", geister);
  document.querySelectorAll(".farbe").forEach((b) => b.classList.toggle("aktiv", b.dataset.farbe === farbe));
  if (hatGespeichert) alleDirty();
  malen();
  zeichneStreifen();
  if (hatGespeichert) sendeSpaeter();
  holeStatus();
  setInterval(holeStatus, 2500);
})();
</script>
</body>
</html>
)MALPAGE";

static constexpr size_t MALMODUS_HTML_SIZE = sizeof(MALMODUS_HTML) - 1;
