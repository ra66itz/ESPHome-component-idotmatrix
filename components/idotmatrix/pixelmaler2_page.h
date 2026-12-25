#pragma once

// Pixel-Maler 2: eigenstaendige Ein-Geraet-Seite unter /pixelmaler2.
// Neuentwurf parallel zum Pixelmaler: klarer Phasenablauf (Lobby, Wortwahl,
// Countdown, Zeichnen, Aufloesung, Ende), Begriffsstapel ohne Wiederholung,
// drei Schwierigkeitsstufen mit Punktwerten, vertrauensbasiertes Erraten.
// Bildausgabe und Panel-Infos nutzen die bestehenden acht Teile mit
// Palettenindizes an /pixelmaler/set; Textausgaben rendert die Seite selbst
// mit der 3x5-Pixelschrift als 32x32-Bild. Keine externen Abhaengigkeiten.

#include <cstddef>

static const char PIXELMALER2_HTML[] = R"PM2(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
<title>Pixel-Maler 2</title>
<style>
  * { box-sizing: border-box; -webkit-tap-highlight-color: transparent; }
  html, body { margin: 0; padding: 0; background: #0a0b0e; color: #e2e8f0;
    font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
    font-size: 16px; }
  body { padding-bottom: calc(84px + env(safe-area-inset-bottom)); }
  .wrap { max-width: 640px; margin: 0 auto; padding: 8px 12px; }
  h1 { font-size: 24px; letter-spacing: 3px; color: #fbbf24; text-align: center; margin: 8px 0 2px; }
  h2 { font-size: 18px; margin: 0 0 8px; }
  .sub { text-align: center; color: #94a3b8; font-size: 13px; margin: 0 0 12px; }

  /* Statusleiste */
  #statusbar { position: sticky; top: 0; z-index: 10; background: rgba(10,11,14,.96);
    border-bottom: 1px solid #1e293b; padding: 6px 12px; }
  #statusbar .row { display: flex; justify-content: space-between; align-items: center;
    max-width: 640px; margin: 0 auto; font-size: 14px; gap: 8px; }
  #statusbar .brand { color: #fbbf24; font-weight: 800; letter-spacing: 1px; }
  #timer { font-variant-numeric: tabular-nums; font-size: 20px; color: #fbbf24; font-weight: 700; }
  #timer.warn { color: #ef4444; }
  #timebar { height: 6px; background: #1e293b; border-radius: 3px; overflow: hidden; margin-top: 4px; }
  #timebar div { height: 100%; background: #34d399; transition: width 1s linear; }
  #timebar div.warn { background: #fbbf24; }
  #timebar div.crit { background: #ef4444; }

  .view { display: none; }
  .view.aktiv { display: block; }

  /* Karten und Knoepfe */
  .card { background: #111827; border: 1px solid #1e293b; border-radius: 8px; padding: 12px; margin: 10px 0; }
  .chips { display: flex; flex-wrap: wrap; gap: 6px; margin: 6px 0 10px; }
  .chip { padding: 6px 12px; border-radius: 999px; font-weight: 700; font-size: 14px; color: #0a0b0e; display: inline-flex; align-items: center; gap: 6px; }
  .chip button { border: 0; background: rgba(0,0,0,.25); color: inherit; border-radius: 50%;
    width: 22px; height: 22px; line-height: 1; cursor: pointer; font-weight: 900; }
  input[type=text] { width: 100%; padding: 12px; font-size: 16px; border-radius: 8px;
    border: 1px solid #334155; background: #1e293b; color: #e2e8f0; }
  .btn { display: block; width: 100%; min-height: 48px; border: 0; border-radius: 8px;
    background: #fbbf24; color: #0a0b0e; font-size: 17px; font-weight: 800; cursor: pointer; margin: 8px 0; }
  .btn:disabled { opacity: .35; }
  .btn.small { display: inline-block; width: auto; min-height: 44px; padding: 8px 14px; font-size: 15px; background: #1e293b; color: #e2e8f0; border: 1px solid #334155; }
  .rowbtns { display: flex; gap: 8px; flex-wrap: wrap; }
  .rowbtns .btn.small { flex: 1 1 0; }

  /* Wortwahl */
  .wordopt { display: flex; justify-content: space-between; align-items: center; width: 100%;
    min-height: 56px; padding: 12px; margin: 8px 0; border-radius: 8px; cursor: pointer;
    border: 1px solid #334155; background: #111827; color: #e2e8f0; font-size: 17px; font-weight: 700; text-align: left; }
  .wordopt .tier { font-size: 12px; font-weight: 800; letter-spacing: 1px; padding: 4px 8px; border-radius: 999px; color: #0a0b0e; }
  .tier.einfach { background: #34d399; } .tier.mittel { background: #fbbf24; } .tier.schwer { background: #ef4444; }

  /* Countdown */
  #countdown-view { text-align: center; padding-top: 20px; }
  #cd-name { font-size: 22px; font-weight: 800; margin: 10px 0; }
  #cd-zahl { font-size: 88px; font-weight: 900; color: #fbbf24; line-height: 1; }
  #cd-runde { color: #94a3b8; }

  /* Zeichenflaeche */
  #brett-card { background: #000; border: 4px solid #1e293b; border-radius: 8px; padding: 4px; margin: 8px 0; }
  #brett { display: block; width: 100%; aspect-ratio: 1 / 1; image-rendering: pixelated; touch-action: none; cursor: crosshair; }
  #luecke { text-align: center; font-family: ui-monospace, Menlo, Consolas, monospace;
    font-size: 18px; letter-spacing: 6px; color: #cbd5e1; margin: 10px 0; }
  #begriff-btn { margin: 0 auto 8px; width: auto; display: block; min-height: 44px; }

  /* Werkzeugleiste unten, immer gleich */
  #toolbar { position: fixed; left: 0; right: 0; bottom: 0; z-index: 10;
    background: rgba(10,11,14,.97); border-top: 1px solid #1e293b;
    padding: 8px 10px calc(8px + env(safe-area-inset-bottom)); }
  #toolbar .innen { max-width: 640px; margin: 0 auto; display: flex; gap: 6px; align-items: center; flex-wrap: wrap; }
  .swatch { width: 44px; height: 44px; border-radius: 8px; border: 3px solid #1e293b; cursor: pointer; flex: 0 0 auto; }
  .swatch.sel { border-color: #fff; }
  .toolbtn { min-height: 44px; min-width: 52px; padding: 6px 10px; border-radius: 8px; border: 1px solid #334155;
    background: #1e293b; color: #e2e8f0; font-size: 14px; font-weight: 700; cursor: pointer; }
  .toolbtn.sel { background: #fbbf24; color: #0a0b0e; border-color: #fbbf24; }
  #ende-btn { margin-left: auto; background: #b91c1c; color: #fff; border-color: #b91c1c; }
  #tool-label { width: 100%; font-size: 12px; color: #64748b; margin-top: 2px; }

  /* Rater */
  .guess-note { font-size: 13px; color: #94a3b8; margin: 4px 0 8px; }
  .guess-grid { display: flex; flex-wrap: wrap; gap: 8px; }
  .guess-btn { min-height: 48px; padding: 10px 16px; border-radius: 8px; border: 0;
    font-size: 16px; font-weight: 800; color: #0a0b0e; cursor: pointer; }
  .guess-btn.fertig { opacity: .35; text-decoration: line-through; }

  /* Aufloesung / Ende */
  .ergebnis-img { display: block; width: 100%; max-width: 260px; margin: 0 auto; image-rendering: pixelated;
    border: 4px solid #1e293b; border-radius: 8px; }
  .punkte-liste { list-style: none; margin: 0; padding: 0; font-size: 15px; }
  .punkte-liste li { display: flex; justify-content: space-between; padding: 6px 2px; border-bottom: 1px solid #1e293b; }
  .plus { color: #34d399; font-weight: 800; }
  .rang { display: flex; justify-content: space-between; align-items: center; padding: 12px;
    border: 1px solid #1e293b; border-radius: 8px; margin: 8px 0; font-size: 17px; background: #111827; }
  .rang.sieger { border-color: #fbbf24; background: rgba(251,191,36,.1); }
  .panel-note { text-align: center; font-size: 12px; color: #64748b; margin: 6px 0 0; }
</style>
</head>
<body>

<div id="statusbar" style="display:none">
  <div class="row">
    <span class="brand">PM2</span>
    <span id="runden-info">Runde 1/2</span>
    <span id="zug-info">Zeichner: -</span>
    <span id="timer">0:00</span>
  </div>
  <div id="timebar" style="display:none"><div></div></div>
</div>

<div class="wrap">

  <!-- LOBBY -->
  <div class="view" id="lobby-view">
    <h1>PIXEL-MALER 2</h1>
    <p class="sub">Einer zeichnet, alle raten. Klarer Ablauf, keine Begriffswiederholungen.</p>
    <div class="card">
      <h2>Spieler</h2>
      <div class="chips" id="spieler-chips"></div>
      <div style="display:flex; gap:8px">
        <input type="text" id="name-input" placeholder="Spielername" maxlength="12" autocomplete="off">
        <button class="btn small" id="add-btn" style="min-width:110px">Eintragen</button>
      </div>
      <div class="panel-note" id="spieler-hinweis"></div>
    </div>
    <div class="card">
      <h2>Zugzeit</h2>
      <div class="rowbtns" id="zeit-btns"></div>
      <h2 style="margin-top:12px">Runden</h2>
      <div class="rowbtns" id="runden-btns"></div>
      <div class="panel-note" id="dauer-hinweis"></div>
    </div>
    <button class="btn" id="start-btn">Spiel starten</button>
    <p class="panel-note">Eine Runde: jeder Spieler ist einmal Zeichner.</p>
  </div>

  <!-- WORTWAHL -->
  <div class="view" id="wort-view">
    <div class="card" style="text-align:center">
      <div id="wort-panel-runde" style="font-size:13px;color:#fbbf24;letter-spacing:2px"></div>
      <div id="wort-panel-name" style="font-size:20px;font-weight:800;margin:4px 0"></div>
      <div style="font-size:12px;color:#64748b">auf dem Panel sichtbar</div>
    </div>
    <h2 style="text-align:center">Wortwahl</h2>
    <p class="sub" id="wort-hinweis"></p>
    <div id="wort-optionen"></div>
    <p class="panel-note">Jedes gewaehlte Wort ist fuer das ganze Spiel verbraucht.</p>
  </div>

  <!-- COUNTDOWN -->
  <div class="view" id="countdown-view">
    <div id="cd-runde"></div>
    <div id="cd-name"></div>
    <div id="cd-zahl">5</div>
    <div class="sub">Geraet an den Zeichner weitergeben</div>
  </div>

  <!-- ZEICHNEN -->
  <div class="view" id="draw-view">
    <div id="brett-card"><canvas id="brett" width="32" height="32"></canvas></div>
    <div id="luecke">_ _ _ _</div>
    <button class="btn small" id="begriff-btn">Begriff zeigen (Zeichner)</button>
    <div class="card">
      <h2>Ratende</h2>
      <div class="guess-note" id="rater-hinweis"></div>
      <div class="guess-grid" id="rater-btns"></div>
    </div>
  </div>

  <!-- AUFLOESUNG -->
  <div class="view" id="reveal-view">
    <h2 style="text-align:center;color:#fbbf24">Aufloesung</h2>
    <p class="sub" id="reveal-text"></p>
    <canvas id="reveal-img" class="ergebnis-img" width="32" height="32"></canvas>
    <div class="card">
      <ul class="punkte-liste" id="reveal-punkte"></ul>
    </div>
    <div class="card" id="reveal-rundenende" style="display:none">
      <h2>Rundenstand</h2>
      <ul class="punkte-liste" id="reveal-stand"></ul>
    </div>
    <button class="btn" id="weiter-btn">Naechster Zug</button>
  </div>

  <!-- ENDE -->
  <div class="view" id="end-view">
    <h2 style="text-align:center;color:#fbbf24">Endergebnis</h2>
    <div id="end-liste"></div>
    <button class="btn" id="neu-btn">Neues Spiel, gleiche Spieler</button>
  </div>

  <p class="panel-note" id="sende-status"></p>
</div>

<!-- Werkzeugleiste: immer unten, immer gleich -->
<div id="toolbar" style="display:none">
  <div class="innen">
    <div id="farbleiste" style="display:flex;gap:5px;flex-wrap:wrap"></div>
    <button class="toolbtn" id="tool-eraser">Radierer</button>
    <button class="toolbtn" id="tool-fill">Fuellen</button>
    <button class="toolbtn" id="tool-undo">Zurueck</button>
    <button class="toolbtn" id="tool-clear">Leeren</button>
    <button class="toolbtn" id="ende-btn">Zug beenden</button>
    <div id="tool-label">Stift mit Farbfeld gewaehlt</div>
  </div>
</div>

<script>
(function () {
  "use strict";
  // ---------------- Konstanten ----------------
  var SIZE = 32, PIX = SIZE * SIZE;
  var CHUNK_SIZE = 128, CHUNK_COUNT = 8, SEND_MS = 300;
  var PALETTE = ["#14161a", "#f5f5f5", "#ff3b30", "#ff9500", "#ffd60a", "#34c759", "#00e5ff", "#0a84ff", "#bf5af2"];
  var PLAYER_COLORS = ["#ff3b30", "#ff9500", "#ffd60a", "#34c759", "#00e5ff", "#0a84ff", "#bf5af2", "#f5f5f5"];
  var TIERS = ["einfach", "mittel", "schwer"];
  var TIER_POINTS = { einfach: 10, mittel: 20, schwer: 30 };
  var WORDS = {
    einfach: ["BAUM","HAUS","KATZE","SONNE","FISCH","AUTO","APFEL","BLUME","BECHER","SCHUH","REGEN","KAMM","HERZ","BOOT","BRILLE","TREPPE","BLATT","BANANE","LAMPE","HAND","EIS","BALL","STERN","WOLKE","SCHLANGE"],
    mittel: ["FAHRRAD","ZAHNBURSTE","REGENSCHIRM","EULE","LEUCHTTURM","GITARRE","GLUEHBIRNE","BRUECKE","SCHNEEMANN","WUERFEL","PAPAGEI","FERNSEHER","SCHLUESSEL","WAL","PILZ","TASCHENLAMPE","FLAMINGO","AMPEL","RAKETE","IGEL","TORTE","BIENE","ANKER","KAKTUS","SANDBURG"],
    schwer: ["NASHORN","VULKAN","BAUMHAUS","WASSERRUTSCHE","FEUERWERK","DELFIN","BUECHERREGAL","SALATKOPF","UHRWERK","POSTBOTEN","GEISTERBAHN","WEINTRAUBE","ZAHNRAD","SPIELUHR","LIBELLE","SOMMERHAUS","SPRUNGTURM","MIKROSKOP","ORCHIDEE","ZUCKERROHR"]
  };
  // 3x5-Pixelschrift der Firmware (95 Zeichen ab ASCII 0x20, je 5 Bytes, Bit 0 = links)
  var FONT3X5_HEX = "00000000000202020002050500000005070507050603020601050402010502050205060202000000040202020401020202010005020500000207020000000002010000070000000000000204040201010705050507020302020707040701070704070407050507040407010704070701070507070404040407050705070705070407000200020000020002010402010204000700070001020402010304020002020507010602050705050305030503060101010603050505030701030107070103010106010505060505070505070202020704040405020505030505010101010705070705050503070605020505050203050301010205050706030503050506010204030702020202050505050205050502020505070705050502050505050202020704020107070101010701010204040704040407020500000000000000070204000000020507050503050305030601010106030505050307010301070701030101060105050605050705050702020207040404050205050305050101010107050707050505030706050205050502030503010102050507060305030505060102040307020202020505050502050505020205050707050505020505050502020207040201070402010204020202020201020402010002050000";

  // ---------------- DOM ----------------
  function $(id) { return document.getElementById(id); }
  var views = { lobby: $("lobby-view"), wort: $("wort-view"), countdown: $("countdown-view"), draw: $("draw-view"), reveal: $("reveal-view"), ende: $("end-view") };
  var brett = $("brett"), ctx = brett.getContext("2d");
  var revealImg = $("reveal-img"), rctx = revealImg.getContext("2d");

  // ---------------- Spielzustand ----------------
  var state = {
    phase: "lobby", players: [], roundsTotal: 2, turnSeconds: 90,
    round: 1, turnInRound: 0, used: {}, word: null, tier: "einfach",
    secondsLeft: 0, countdown: 5, solved: {}, history: [],
    pixels: new Uint8Array(PIX), colorIdx: 1, tool: "pen", painting: false,
    panelTested: false
  };
  var timerId = null;

  function drawer() { return state.players[state.turnInRound]; }
  function guessers() { return state.players.filter(function (p, i) { return i !== state.turnInRound; }); }
  function turnNumber() { return (state.round - 1) * state.players.length + state.turnInRound + 1; }
  function totalTurns() { return state.roundsTotal * state.players.length; }
  function isRoundEnd() { return state.turnInRound === state.players.length - 1; }

  function show(name) {
    Object.keys(views).forEach(function (k) { views[k].classList.toggle("aktiv", k === name); });
    $("statusbar").style.display = name === "lobby" || name === "ende" ? "none" : "block";
    $("toolbar").style.display = name === "draw" ? "block" : "none";
    state.phase = name;
    if (name !== "draw" && timerId) { clearInterval(timerId); timerId = null; }
  }

  // ---------------- Panel: 3x5-Schrift auf 32x32 ----------------
  function foldText(s) {
    var m = { "\u00c4":"AE", "\u00d6":"OE", "\u00dc":"UE", "\u00e4":"AE", "\u00f6":"OE", "\u00fc":"UE", "\u00df":"SS" };
    var out = "";
    s = String(s).toUpperCase();
    for (var i = 0; i < s.length; i++) out += m[s[i]] || s[i];
    return out.replace(/[^ -~]/g, "");
  }
  function glyph(ch) {
    var c = ch.charCodeAt(0);
    if (c < 0x20 || c > 0x7E) return null;
    var off = (c - 0x20) * 10, rows = [];
    for (var r = 0; r < 5; r++) {
      var b = parseInt(FONT3X5_HEX.substr(off + r * 2, 2), 16);
      rows.push([b & 1, (b >> 1) & 1, (b >> 2) & 1]);
    }
    return rows;
  }
  function textWidth(s, scale) { return foldText(s).length * 4 * scale - scale; }
  function drawText(grid, text, x0, y0, scale, color) {
    var s = foldText(text), x = x0;
    for (var i = 0; i < s.length; i++) {
      var g = glyph(s[i]);
      if (!g) { x += 4 * scale; continue; }
      for (var r = 0; r < 5; r++) for (var c = 0; c < 3; c++) {
        if (!g[r][c]) continue;
        for (var sy = 0; sy < scale; sy++) for (var sx = 0; sx < scale; sx++) {
          var px = x + c * scale + sx, py = y0 + r * scale + sy;
          if (px >= 0 && px < SIZE && py >= 0 && py < SIZE) grid[py * SIZE + px] = color;
        }
      }
      x += 4 * scale;
    }
  }
  function centeredX(text, scale) { return Math.floor((SIZE - textWidth(text, scale)) / 2); }
  // lines: [{t, y, scale, c}]
  function panelFrame(lines) {
    var g = new Uint8Array(PIX);
    lines.forEach(function (l) { drawText(g, l.t, centeredX(l.t, l.scale || 1), l.y, l.scale || 1, l.c || 1); });
    return g;
  }

  // ---------------- Panel-Uebertragung ----------------
  var sendPending = false, sending = false, sendTimer = null, lastSend = 0;
  function encode(bytes) {
    var bin = "";
    for (var i = 0; i < bytes.length; i++) bin += String.fromCharCode(bytes[i]);
    return btoa(bin).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
  }
  function encodeChunk(frame, index) {
    var start = index * CHUNK_SIZE, part = frame.slice(start, start + CHUNK_SIZE);
    return encode(part);
  }
  function setStatus(msg) { $("sende-status").textContent = msg; }
  async function sendFrame(frame) {
    sending = true;
    setStatus("Panel wird aktualisiert ...");
    try {
      for (var chunk = 0; chunk < CHUNK_COUNT; chunk++) {
        var last = chunk === CHUNK_COUNT - 1 ? "&last=1" : "";
        var resp = await fetch("/pixelmaler/set?i=" + chunk + "&v=" + encodeChunk(frame, chunk) + last, { method: "POST", cache: "no-store" });
        if (!resp.ok) throw new Error("HTTP " + resp.status);
      }
      setStatus("");
    } catch (e) {
      setStatus("Panel nicht erreichbar (" + e.message + "). Spiel laeuft weiter.");
    }
    sending = false;
  }
  function pushPanel(frame, immediate) {
    if (immediate) { sendFrame(frame); return; }
    sendPending = true;
    if (sending || sendTimer !== null) return;
    var wait = Math.max(0, SEND_MS - (Date.now() - lastSend));
    sendTimer = setTimeout(function () { sendTimer = null; if (sendPending) { sendPending = false; lastSend = Date.now(); sendFrame(frame); } }, wait);
  }

  // ---------------- Brett malen ----------------
  function paintBrett() {
    ctx.fillStyle = "#000"; ctx.fillRect(0, 0, SIZE, SIZE);
    for (var p = 0; p < PIX; p++) {
      if (!state.pixels[p]) continue;
      ctx.fillStyle = PALETTE[state.pixels[p]];
      ctx.fillRect(p % SIZE, Math.floor(p / SIZE), 1, 1);
    }
  }
  function pushUndo() {
    state.history.push(state.pixels.slice());
    if (state.history.length > 30) state.history.shift();
  }
  function paintCell(x, y) {
    var idx = y * SIZE + x;
    state.pixels[idx] = state.tool === "eraser" ? 0 : state.colorIdx;
  }
  function floodFill(x, y) {
    var target = state.pixels[y * SIZE + x], repl = state.colorIdx;
    if (target === repl) return;
    var stack = [y * SIZE + x];
    while (stack.length) {
      var idx = stack.pop();
      if (state.pixels[idx] !== target) continue;
      state.pixels[idx] = repl;
      var cx = idx % SIZE, cy = Math.floor(idx / SIZE);
      if (cx > 0) stack.push(idx - 1);
      if (cx < SIZE - 1) stack.push(idx + 1);
      if (cy > 0) stack.push(idx - SIZE);
      if (cy < SIZE - 1) stack.push(idx + SIZE);
    }
  }
  function brettCell(e) {
    var r = brett.getBoundingClientRect();
    var x = Math.floor((e.clientX - r.left) / r.width * SIZE);
    var y = Math.floor((e.clientY - r.top) / r.height * SIZE);
    if (x < 0 || x >= SIZE || y < 0 || y >= SIZE) return null;
    return { x: x, y: y };
  }
  brett.addEventListener("pointerdown", function (e) {
    if (state.phase !== "draw") return;
    var c = brettCell(e); if (!c) return;
    e.preventDefault();
    brett.setPointerCapture(e.pointerId);
    pushUndo();
    if (state.tool === "fill") { floodFill(c.x, c.y); }
    else { state.painting = true; paintCell(c.x, c.y); }
    paintBrett(); pushPanel(state.pixels);
  });
  brett.addEventListener("pointermove", function (e) {
    if (state.phase !== "draw" || !state.painting) return;
    var c = brettCell(e); if (!c) return;
    paintCell(c.x, c.y); paintBrett(); pushPanel(state.pixels);
  });
  ["pointerup", "pointercancel", "pointerleave"].forEach(function (ev) {
    brett.addEventListener(ev, function () { state.painting = false; pushPanel(state.pixels, true); });
  });

  // ---------------- Lobby ----------------
  var PLAYER_COLORS_IDX = [2, 3, 4, 5, 6, 7, 8, 1]; // Palettenindizes fuer Spielerfarben
  function playerPalette(i) { return PLAYER_COLORS_IDX[i % PLAYER_COLORS_IDX.length]; }
  function renderLobby() {
    var chips = $("spieler-chips");
    chips.innerHTML = "";
    state.players.forEach(function (p, i) {
      var chip = document.createElement("span");
      chip.className = "chip";
      chip.style.background = PALETTE[p.colorIdx];
      chip.textContent = p.name;
      var del = document.createElement("button");
      del.textContent = "x";
      del.addEventListener("click", function () {
        if (state.players.length <= 1) return;
        state.players.splice(i, 1); renderLobby();
      });
      chip.appendChild(del);
      chips.appendChild(chip);
    });
    $("spieler-hinweis").textContent = state.players.length + " Spieler eingetragen. Minimum 2, Maximum 8.";
    var zbtns = $("zeit-btns"); zbtns.innerHTML = "";
    [60, 90, 120].forEach(function (v) {
      var b = document.createElement("button");
      b.className = "btn small"; b.textContent = v + " s";
      b.style.background = state.turnSeconds === v ? "#fbbf24" : "#1e293b";
      b.style.color = state.turnSeconds === v ? "#0a0b0e" : "#e2e8f0";
      b.addEventListener("click", function () { state.turnSeconds = v; renderLobby(); });
      zbtns.appendChild(b);
    });
    var rbtns = $("runden-btns"); rbtns.innerHTML = "";
    [1, 2, 3, 5].forEach(function (v) {
      var b = document.createElement("button");
      b.className = "btn small"; b.textContent = v;
      b.style.background = state.roundsTotal === v ? "#fbbf24" : "#1e293b";
      b.style.color = state.roundsTotal === v ? "#0a0b0e" : "#e2e8f0";
      b.addEventListener("click", function () { state.roundsTotal = v; renderLobby(); });
      rbtns.appendChild(b);
    });
    if (state.players.length >= 2) {
      var min = Math.round(state.roundsTotal * state.players.length * (state.turnSeconds + 5) / 60);
      $("dauer-hinweis").textContent = "Ca.-Dauer: etwa " + min + " Minuten.";
    } else $("dauer-hinweis").textContent = "";
    $("start-btn").disabled = state.players.length < 2;
  }
  function addPlayer() {
    var name = $("name-input").value.trim();
    if (!name || state.players.length >= 8) return;
    if (state.players.some(function (p) { return p.name.toLowerCase() === name.toLowerCase(); })) return;
    state.players.push({ name: name, colorIdx: playerPalette(state.players.length), score: 0 });
    $("name-input").value = "";
    renderLobby();
  }
  $("add-btn").addEventListener("click", addPlayer);
  $("name-input").addEventListener("keydown", function (e) { if (e.key === "Enter") addPlayer(); });
  $("start-btn").addEventListener("click", startGame);

  // ---------------- Spielstart / Wortwahl ----------------
  function startGame() {
    if (state.players.length < 2) return;
    state.round = 1; state.turnInRound = 0;
    state.players.forEach(function (p) { p.score = 0; });
    nextWordChoice();
  }
  function drawThree() {
    var picks = [];
    TIERS.forEach(function (t) {
      var pool = WORDS[t].filter(function (w) { return !state.used[w]; });
      if (!pool.length) pool = WORDS[t].slice();
      picks.push(pool[Math.floor(Math.random() * pool.length)]);
    });
    return picks;
  }
  function nextWordChoice() {
    state.choice = drawThree();
    var d = drawer();
    $("wort-panel-runde").textContent = "RUNDE " + state.round + "/" + state.roundsTotal;
    $("wort-panel-name").textContent = d.name + " ist dran";
    $("wort-hinweis").textContent = d.name + ", such einen Begriff. Die Stufe legt die Punkte fest.";
    var box = $("wort-optionen"); box.innerHTML = "";
    state.choice.forEach(function (w, i) {
      var t = TIERS[i];
      var b = document.createElement("button");
      b.className = "wordopt";
      b.innerHTML = "<span>" + w.charAt(0) + w.slice(1).toLowerCase() + "</span>" +
        "<span class='tier " + t + "'>" + t.toUpperCase() + " " + TIER_POINTS[t] + " P.</span>";
      b.addEventListener("click", function () { beginTurn(w, t); });
      box.appendChild(b);
    });
    updateStatusbar();
    show("wort");
    // Panel kuendigt den Zeichner an
    pushPanel(panelFrame([
      { t: "RUNDE " + state.round + "/" + state.roundsTotal, y: 6, c: 4 },
      { t: d.name, y: 14, c: 1, scale: 1 },
      { t: "IST DRAN", y: 22, c: 6 }
    ]), true);
  }
  function beginTurn(word, tier) {
    state.word = word; state.tier = tier; state.used[word] = true;
    state.pixels = new Uint8Array(PIX); state.history = []; state.solved = {};
    state.countdown = 5;
    show("countdown");
    $("cd-runde").textContent = "Runde " + state.round + " von " + state.roundsTotal;
    $("cd-name").textContent = "Zeichner: " + drawer().name;
    updateStatusbar();
    tickCountdown();
  }
  function tickCountdown() {
    if (state.phase !== "countdown") return;
    $("cd-zahl").textContent = state.countdown;
    var d = drawer();
    var g = new Uint8Array(PIX);
    drawText(g, d.name, centeredX(d.name, 1), 4, 1, 1);
    drawText(g, "RUNDE " + state.round + "/" + state.roundsTotal, centeredX("RUNDE " + state.round + "/" + state.roundsTotal, 1), 12, 1, 4);
    drawText(g, String(state.countdown), centeredX(String(state.countdown), 5), 18, 5, 3);
    pushPanel(g, true);
    if (state.countdown <= 0) { startDrawPhase(); return; }
    state.countdown -= 1;
    setTimeout(tickCountdown, 1000);
  }
  function startDrawPhase() {
    state.secondsLeft = state.turnSeconds;
    state.tool = "pen"; state.colorIdx = 1;
    renderToolbar();
    renderLuecke();
    renderRater();
    paintBrett();
    updateStatusbar();
    show("draw");
    pushPanel(state.pixels, true);
    timerId = setInterval(function () {
      state.secondsLeft -= 1;
      updateTimer();
      if (state.secondsLeft <= 0) finishTurn();
    }, 1000);
    updateTimer();
  }
  function updateTimer() {
    var m = Math.floor(Math.max(0, state.secondsLeft) / 60), s = Math.max(0, state.secondsLeft) % 60;
    $("timer").textContent = m + ":" + (s < 10 ? "0" : "") + s;
    $("timer").className = state.secondsLeft <= 10 ? "warn" : "";
    var bar = $("timebar");
    bar.style.display = "block";
    var ratio = Math.max(0, state.secondsLeft) / state.turnSeconds;
    var fill = bar.firstElementChild;
    fill.style.width = (ratio * 100) + "%";
    fill.className = ratio > 0.5 ? "" : (ratio > 0.2 ? "warn" : "crit");
  }
  function updateStatusbar() {
    $("runden-info").textContent = "Runde " + state.round + "/" + state.roundsTotal;
    $("zug-info").textContent = "Zug " + turnNumber() + "/" + totalTurns() + " · " + (drawer() ? drawer().name : "-");
  }
  function renderLuecke() {
    var w = state.word || "";
    $("luecke").textContent = w.split("").join(" ") || "-";
    $("luecke").dataset.offen = "0";
    $("begriff-btn").textContent = "Begriff zeigen (Zeichner)";
  }
  $("begriff-btn").addEventListener("click", function () {
    var show = $("luecke").dataset.offen === "1";
    if (show) { renderLuecke(); $("luecke").dataset.offen = "0"; $("begriff-btn").textContent = "Begriff zeigen (Zeichner)"; }
    else { $("luecke").textContent = state.word; $("luecke").dataset.offen = "1"; $("begriff-btn").textContent = "Begriff verbergen"; }
  });

  // ---------------- Ratende ----------------
  function renderRater() {
    var g = guessers();
    var rest = g.filter(function (p) { return state.solved[p.name] === undefined; }).length;
    $("rater-hinweis").textContent = rest + " von " + g.length + " raten noch. Alle geloest = Zug sofort zu Ende.";
    var box = $("rater-btns"); box.innerHTML = "";
    g.forEach(function (p) {
      var b = document.createElement("button");
      b.className = "guess-btn" + (state.solved[p.name] !== undefined ? " fertig" : "");
      b.style.background = PALETTE[p.colorIdx];
      b.textContent = p.name + (state.solved[p.name] !== undefined ? " \u2713" : "");
      b.addEventListener("click", function () {
        if (state.solved[p.name] !== undefined) return;
        state.solved[p.name] = state.secondsLeft;
        renderRater();
        if (guessers().every(function (q) { return state.solved[q.name] !== undefined; })) finishTurn();
      });
      box.appendChild(b);
    });
  }

  // ---------------- Werkzeuge ----------------
  function renderToolbar() {
    var f = $("farbleiste"); f.innerHTML = "";
    PALETTE.forEach(function (hex, i) {
      if (i === 0) return; // AUS = Radierer
      var b = document.createElement("button");
      b.className = "swatch" + (state.colorIdx === i && state.tool === "pen" ? " sel" : "");
      b.style.background = hex;
      b.setAttribute("aria-label", "Farbe " + i);
      b.addEventListener("click", function () { state.colorIdx = i; state.tool = "pen"; renderToolbar(); });
      f.appendChild(b);
    });
    $("tool-eraser").className = "toolbtn" + (state.tool === "eraser" ? " sel" : "");
    $("tool-fill").className = "toolbtn" + (state.tool === "fill" ? " sel" : "");
    $("tool-label").textContent = state.tool === "fill" ? "Flaeche fuellen gewaehlt" :
      (state.tool === "eraser" ? "Radierer gewaehlt" : "Stift, Farbe " + state.colorIdx);
  }
  $("tool-eraser").addEventListener("click", function () { state.tool = "eraser"; renderToolbar(); });
  $("tool-fill").addEventListener("click", function () { state.tool = state.tool === "fill" ? "pen" : "fill"; renderToolbar(); });
  $("tool-undo").addEventListener("click", function () {
    if (!state.history.length) return;
    state.pixels = state.history.pop();
    paintBrett(); pushPanel(state.pixels);
  });
  $("tool-clear").addEventListener("click", function () {
    if (state.phase !== "draw") return;
    pushUndo();
    state.pixels = new Uint8Array(PIX);
    paintBrett(); pushPanel(state.pixels, true);
  });
  $("ende-btn").addEventListener("click", function () { if (state.phase === "draw") finishTurn(); });

  // ---------------- Zug auswerten ----------------
  function finishTurn() {
    if (state.phase !== "draw") return;
    if (timerId) { clearInterval(timerId); timerId = null; }
    var base = TIER_POINTS[state.tier];
    var solvers = [], missed = [];
    guessers().forEach(function (p) {
      if (state.solved[p.name] !== undefined) solvers.push({ p: p, sec: state.solved[p.name] });
      else missed.push(p.name);
    });
    solvers.sort(function (a, b) { return b.sec - a.sec; });
    var gain = {};
    solvers.forEach(function (s) { gain[s.p.name] = base + s.sec; s.p.score += base + s.sec; });
    var drawerP = drawer();
    gain[drawerP.name] = base * solvers.length;
    drawerP.score += base * solvers.length;

    // Reveal-Ansicht
    $("reveal-text").innerHTML = drawerP.name + " hat <b>" + state.word + "</b> (" + state.tier +
      ") gezeichnet. " + (solvers.length ? solvers.length + " geloest." : "Niemand hat es geloest.");
    rctx.fillStyle = "#000"; rctx.fillRect(0, 0, SIZE, SIZE);
    for (var p = 0; p < PIX; p++) {
      if (!state.pixels[p]) continue;
      rctx.fillStyle = PALETTE[state.pixels[p]];
      rctx.fillRect(p % SIZE, Math.floor(p / SIZE), 1, 1);
    }
    var list = $("reveal-punkte"); list.innerHTML = "";
    solvers.forEach(function (s) {
      var li = document.createElement("li");
      li.innerHTML = "<span style='color:" + PALETTE[s.p.colorIdx] + "'>" + s.p.name + " \u2713 (mit " + s.sec + " s Rest)</span><span class='plus'>+" + gain[s.p.name] + "</span>";
      list.appendChild(li);
    });
    if (missed.length) {
      var li2 = document.createElement("li");
      li2.innerHTML = "<span style='color:#64748b'>Nicht geloest: " + missed.join(", ") + "</span><span></span>";
      list.appendChild(li2);
    }
    var li3 = document.createElement("li");
    li3.innerHTML = "<span>Zeichner " + drawerP.name + "</span><span class='plus'>+" + gain[drawerP.name] + "</span>";
    list.appendChild(li3);

    var rundenEnde = isRoundEnd();
    $("weiter-btn").textContent = turnNumber() >= totalTurns() ? "Zum Endergebnis" : "Naechster Zug";
    var stand = $("reveal-rundenende");
    stand.style.display = rundenEnde ? "block" : "none";
    if (rundenEnde) {
      var slist = $("reveal-stand"); slist.innerHTML = "";
      state.players.slice().sort(function (a, b) { return b.score - a.score; }).forEach(function (p) {
        var li = document.createElement("li");
        li.innerHTML = "<span style='color:" + PALETTE[p.colorIdx] + "'>" + p.name + "</span><span class='plus'>" + p.score + " P.</span>";
        slist.appendChild(li);
      });
    }
    show("reveal");

    // Panel zeigt Loesung, bei Rundenende zusaetzlich den Fuehrenden
    var lines;
    if (rundenEnde) {
      var top = state.players.slice().sort(function (a, b) { return b.score - a.score; })[0];
      lines = panelFrame([
        { t: "LOESUNG:", y: 4, c: 4 },
        { t: state.word, y: 10, c: 1 }
      ]);
      drawText(lines, "RUNDE " + state.round + " ENDE", centeredX("RUNDE " + state.round + " ENDE", 1), 18, 1, 4);
      drawText(lines, top.name + " " + top.score, centeredX(top.name + " " + top.score, 1), 26, 1, 5);
    } else {
      lines = panelFrame([
        { t: "LOESUNG:", y: 6, c: 4 },
        { t: state.word, y: 14, c: 1 },
        { t: solvers.length + " GELOEST", y: 24, c: 6 }
      ]);
    }
    pushPanel(lines, true);
  }
  $("weiter-btn").addEventListener("click", function () {
    if (turnNumber() >= totalTurns()) { showEnd(); return; }
    var next = state.turnInRound + 1;
    if (next >= state.players.length) { state.turnInRound = 0; state.round += 1; }
    else state.turnInRound = next;
    nextWordChoice();
  });

  // ---------------- Ende ----------------
  function showEnd() {
    var box = $("end-liste"); box.innerHTML = "";
    var sorted = state.players.slice().sort(function (a, b) { return b.score - a.score; });
    sorted.forEach(function (p, i) {
      var div = document.createElement("div");
      div.className = "rang" + (i === 0 ? " sieger" : "");
      div.innerHTML = "<span>" + (i + 1) + ". <span style='color:" + PALETTE[p.colorIdx] + ";font-weight:800'>" + p.name + "</span>" + (i === 0 ? " \uD83C\uDFC6" : "") + "</span><span>" + p.score + " P.</span>";
      box.appendChild(div);
    });
    show("ende");
    var w = sorted[0];
    pushPanel(panelFrame([
      { t: "SIEGER", y: 4, c: 4 },
      { t: w.name, y: 12, c: 1 },
      { t: w.score + " PUNKTE", y: 20, c: 5 },
      { t: "SPIEL ENDE", y: 26, c: 6 }
    ]), true);
  }
  $("neu-btn").addEventListener("click", function () {
    state.round = 1; state.turnInRound = 0;
    nextWordChoice();
  });

  // ---------------- Start ----------------
  renderLobby();
  show("lobby");
})();
</script>
</body>
</html>
)PM2";

static constexpr size_t PIXELMALER2_HTML_SIZE = sizeof(PIXELMALER2_HTML) - 1;
