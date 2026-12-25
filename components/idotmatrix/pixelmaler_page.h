#pragma once

// Pixelmaler: eigenstaendige Ein-Geraet-Seite unter /pixelmaler.
// Ein Browser verwaltet Spielstand, Spielmodi, Teams und Punkte. Die
// Bildausgabe sendet acht Teile mit Palettenindizes an /pixelmaler/set,
// damit jedes Pixel seine eigene RGB-Farbe behalten kann. Keine externen
// Abhaengigkeiten, offline am Geraet.

#include <cstddef>

static const char PIXELMALER_HTML[] = R"PXM(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, minimum-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
<title>Pixelmaler &middot; Hardwaretest</title>
<style>
  :root {
    --creme: #f6f3ea;
    --lavendel: #e8e5f3;
    --gold: #f6d56b;
    --gold-dunkel: #805d18;
    --nacht: #29324a;
    --blau: #35566b;
    --grau: #6f7890;
    --linie: #d4d0e2;
    --weiss: #ffffff;
    --gruen: #d8f0df;
    --gruen-dunkel: #285c46;
    --rot: #fbe4e4;
    --rot-dunkel: #9b4747;
  }
  * { box-sizing: border-box; }
  html {
    min-height: 100%;
    background: var(--creme);
    touch-action: pan-x pan-y;
    overscroll-behavior: none;
  }
  body {
    margin: 0;
    min-height: 100vh;
    min-height: 100dvh;
    touch-action: pan-x pan-y;
    overscroll-behavior: none;
    font-family: -apple-system, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif;
    color: var(--nacht);
    background-color: var(--creme);
    background-image: linear-gradient(135deg, rgba(255,255,255,.72), rgba(255,255,255,0) 52%), conic-gradient(from 90deg at 50% 50%, var(--lavendel) 25%, var(--creme) 0 50%, var(--lavendel) 0 75%, var(--creme) 0);
    background-size: auto, 120px 120px;
  }
  button, input, select {
    border-radius: 0;
    touch-action: manipulation;
  }
  button {
    font: inherit;
    font-size: 16px;
    line-height: 1.2;
    min-height: 44px;
    font-weight: 700;
    padding: 8px 12px;
    border: 2px solid var(--linie);
    background: var(--weiss);
    color: var(--nacht);
    box-shadow: 0 3px 0 #d4cfe3, 0 7px 14px rgba(64,58,100,.10);
    cursor: pointer;
  }
  button:hover { background: #f4f1fa; }
  button:active { transform: translate(2px, 2px); box-shadow: 0 1px 0 #d4cfe3; }
  button:disabled { opacity: .42; cursor: default; transform: none; }
  button.aktiv, button.primary { background: var(--gold); border-color: #e7bd4a; }
  button.success { background: var(--gruen); border-color: #9fcdb7; color: var(--gruen-dunkel); }
  button.danger { background: var(--rot); border-color: #e7a4a4; color: var(--rot-dunkel); }
  input, select {
    font: inherit;
    font-size: 16px;
    line-height: 1.2;
    min-height: 44px;
    max-width: 100%;
    padding: 8px 10px;
    border: 2px solid var(--linie);
    background: var(--weiss);
    color: var(--nacht);
  }
  input[type=number] { width: 110px; max-width: 100%; }
  header {
    padding: 12px 16px;
    padding-top: calc(12px + env(safe-area-inset-top, 0px));
    padding-right: calc(16px + env(safe-area-inset-right, 0px));
    padding-left: calc(16px + env(safe-area-inset-left, 0px));
    background: rgba(255,255,255,.88);
    border-bottom: 2px solid var(--linie);
  }
  header .innen, main { max-width: 760px; margin: 0 auto; }
  header .kopf { display: flex; flex-wrap: wrap; align-items: center; justify-content: space-between; gap: 12px; }
  h1 { margin: 0; font-size: 25px; letter-spacing: .12em; text-transform: uppercase; }
  header a { color: var(--blau); font-weight: 700; }
  .verbindung { display: flex; flex-wrap: wrap; align-items: center; gap: 8px; margin-top: 8px; color: var(--grau); font-size: 14px; }
  #verbindung { min-width: 0; overflow-wrap: anywhere; }
  .punkt { width: 10px; height: 10px; flex: none; background: #cf222e; }
  .punkt.ok { background: #2ea043; }
  main {
    padding: 12px 16px 28px;
    padding-right: calc(16px + env(safe-area-inset-right, 0px));
    padding-bottom: calc(28px + env(safe-area-inset-bottom, 0px));
    padding-left: calc(16px + env(safe-area-inset-left, 0px));
  }
  nav { display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 6px; margin-bottom: 10px; }
  nav button { min-width: 0; padding: 8px 6px; font-size: 14px; line-height: 1.15; }
  .karte {
    padding: 16px;
    border: 2px solid #ded9eb;
    background: rgba(255,255,255,.92);
    box-shadow: 0 4px 0 #e1ddec, 0 12px 22px rgba(64,58,100,.09);
  }
  .karte + .karte { margin-top: 10px; }
  h2 { margin: 0 0 10px; font-size: 19px; text-transform: uppercase; letter-spacing: .04em; }
  h3 { margin: 14px 0 8px; font-size: 16px; }
  .feld { margin-bottom: 10px; }
  .feld > label, .label { display: block; margin-bottom: 5px; color: var(--grau); font-size: 14px; line-height: 1.2; }
  .setup-grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; }
  .setup-grid .feld { min-width: 0; }
  .setup-grid input { width: 100%; min-width: 0; }
  #drawer-select { width: 100%; }
  .zeile { display: flex; flex-wrap: wrap; align-items: center; gap: 8px; }
  .spielerliste { display: grid; gap: 8px; margin-top: 12px; }
  .spieler { display: flex; align-items: center; gap: 8px; padding: 9px; background: #f0edf7; }
  .spieler span { flex: 1; min-width: 0; overflow-wrap: anywhere; }
  .spieler .editierbarer-name { cursor: text; touch-action: manipulation; text-decoration: underline dotted; text-underline-offset: 3px; }
  .spieler .editierbarer-name:focus { outline: 2px solid var(--gold-dunkel); outline-offset: 2px; }
  .spieler .name-edit { flex: 1; min-width: 140px; }
  .spieler button { padding: 6px 10px; }
  .hinweis { color: var(--grau); font-size: 14px; }
  .fehler { padding: 10px; border: 2px solid #e7a4a4; background: var(--rot); color: var(--rot-dunkel); }
  .versteckt { display: none !important; }
  .timer { margin-left: auto; color: var(--gold-dunkel); font-size: 46px; line-height: 1; font-weight: 900; font-variant-numeric: tabular-nums; }
  .begriff { margin: 16px 0; text-align: center; font-size: 34px; line-height: 1.15; font-weight: 900; overflow-wrap: anywhere; }
  .brett-rahmen { width: 100%; max-width: 640px; margin: 10px auto; }
  canvas {
    display: block;
    width: 100%;
    height: auto;
    aspect-ratio: 1 / 1;
    border: 4px solid #b7b1cf;
    border-radius: 0;
    background: #e8e4f0;
    image-rendering: pixelated;
    touch-action: none;
    cursor: crosshair;
    box-shadow: 0 5px 0 #c9c3dc, 0 14px 22px rgba(64,58,100,.12);
  }
  canvas.nicht-aktiv { cursor: default; }
  .werkzeuge { display: flex; flex-wrap: wrap; justify-content: center; gap: 8px; margin-top: 10px; }
  .werkzeuge button { padding: 10px; }
  .werkzeuge svg { display: block; width: 28px; height: 28px; }
  .farben { display: flex; flex-wrap: wrap; justify-content: center; gap: 8px; }
  .farbe { width: 44px; height: 44px; min-height: 44px; padding: 0; border: 4px solid #b7b1cf; }
  .farbe.aktiv { border-color: var(--gold-dunkel); }
  .status { min-height: 24px; margin: 12px 0; color: var(--grau); font-size: 14px; }
  .status.ok { color: var(--gruen-dunkel); }
  .status.fehler { padding: 0; border: 0; background: transparent; color: var(--rot-dunkel); }
  .ergebnis { margin-top: 14px; color: var(--blau); font-weight: 700; }
  .countdown {
    position: fixed;
    inset: 0;
    z-index: 50;
    display: flex;
    align-items: center;
    justify-content: center;
    padding: 24px;
    text-align: center;
    background-color: rgba(246,243,234,.97);
    background-image: conic-gradient(from 90deg at 50% 50%, var(--lavendel) 25%, var(--creme) 0 50%, var(--lavendel) 0 75%, var(--creme) 0);
    background-size: 120px 120px;
  }
  .countdown .gross { margin: 14px 0; font-size: clamp(42px, 12vw, 82px); line-height: 1.05; font-weight: 900; overflow-wrap: anywhere; }
  .countdown .zahl { color: var(--gold-dunkel); font-size: clamp(76px, 22vw, 150px); line-height: 1; font-weight: 900; font-variant-numeric: tabular-nums; }
  .fuss { margin-top: 14px; color: var(--grau); font-size: 13px; text-align: center; }
  .spieler { flex-wrap: wrap; }
  .spieler select { flex: 1 1 160px; min-width: 0; }
  .spieler .points { flex: 0 0 auto; color: var(--gold-dunkel); font-weight: 900; }
  .wertung { border-color: #e7bd4a; background: #fff0c9; }
  .wertung #no-point { margin-top: 10px; }
  #score-players button { width: 100%; }
  .winner { margin-bottom: 18px; text-align: center; }
  .statistik { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px; }
  .statistik > div { padding: 10px; background: #f0edf7; text-align: center; }
  .statistik strong { display: block; color: var(--nacht); font-size: 25px; }
  .statistik span { color: var(--grau); font-size: 13px; }
  .verlauf { max-height: 360px; overflow-y: auto; }
  @media (max-width: 520px) {
    header {
      padding: 10px 12px;
      padding-top: calc(10px + env(safe-area-inset-top, 0px));
      padding-right: calc(12px + env(safe-area-inset-right, 0px));
      padding-left: calc(12px + env(safe-area-inset-left, 0px));
    }
    main {
      padding: 10px 12px 24px;
      padding-right: calc(12px + env(safe-area-inset-right, 0px));
      padding-bottom: calc(24px + env(safe-area-inset-bottom, 0px));
      padding-left: calc(12px + env(safe-area-inset-left, 0px));
    }
    .karte { padding: 12px; }
    .setup-grid { gap: 8px; }
    .timer { font-size: 34px; }
    .begriff { font-size: 28px; }
  }
  @media (max-width: 350px) {
    h1 { font-size: 22px; }
    nav button { padding-right: 4px; padding-left: 4px; font-size: 12px; }
    .karte { padding: 10px; }
  }
</style>
</head>
<body>
<header>
  <div class="innen">
    <div class="kopf">
      <h1>Pixelmaler</h1>
      <a href="/mal">Panel-App</a>
    </div>
    <div class="verbindung" aria-live="polite">
      <span class="punkt" id="punkt"></span>
      <span id="verbindung">Status wird geladen &hellip;</span>
      <span class="timer versteckt" id="timer">0:00</span>
    </div>
  </div>
</header>
<main>
  <nav aria-label="Ansichten">
    <button type="button" id="view-host" class="aktiv">Host</button>
    <button type="button" id="view-drawer">Zeichner</button>
    <button type="button" id="open-settings">Einrichtung</button>
  </nav>
  <div class="status" id="send-status" role="status" aria-live="polite"></div>

  <section id="host-view">
    <div class="karte" id="setup-panel">
      <h2>Spiel einrichten</h2>
      <div class="feld">
        <span class="label">Spielmodus</span>
        <div class="zeile">
          <button type="button" id="mode-free" class="aktiv" aria-pressed="true">Jeder gegen jeden</button>
          <button type="button" id="mode-teams" aria-pressed="false">Teams</button>
        </div>
      </div>
      <div class="setup-grid">
        <div class="feld">
          <label for="round-seconds">Zeichenzeit pro Spieler in Sekunden</label>
          <input id="round-seconds" type="number" min="10" max="300" step="5" value="30">
        </div>
        <div class="feld">
          <label for="total-rounds">Anzahl der Runden</label>
          <input id="total-rounds" type="number" min="1" max="20" step="1" value="1">
        </div>
      </div>
      <div class="feld">
        <label for="drawer-select">Erster Zeichner</label>
        <select id="drawer-select"></select>
      </div>
      <p class="hinweis" id="planned">Geplante Dauer: ca. 0 Sek. bei 0 Spielern.</p>
      <h3>Spieler</h3>
      <div class="zeile">
        <input id="new-player" type="text" maxlength="24" placeholder="Name" autocomplete="off" style="flex:1;min-width:140px">
        <button type="button" id="add-player">Hinzufügen</button>
      </div>
      <div class="spielerliste" id="players"></div>
      <p class="hinweis">Spielernamen per Doppelklick oder Doppeltipp ändern. Enter speichert, Escape bricht ab.</p>
      <div id="team-setup" class="versteckt">
        <h3>Teams</h3>
        <div class="zeile">
          <input id="new-team" type="text" maxlength="24" placeholder="Teamname" autocomplete="off" style="flex:1;min-width:140px" aria-label="Name des neuen Teams">
          <button type="button" id="add-team">Hinzufügen</button>
        </div>
        <div class="spielerliste" id="teams"></div>
        <p class="hinweis">Auch Teamnamen kannst du per Doppelklick oder Doppeltipp ändern.</p>
        <p class="hinweis">Lege mindestens zwei Teams an und ordne jede Person zu. Beim Zeichnen kann nur eine andere Person aus dem eigenen Team den Punkt für dieses Team erhalten.</p>
      </div>
      <p class="fehler versteckt" id="setup-error" role="alert"></p>
      <div class="zeile" style="margin-top:14px">
        <button type="button" class="primary" id="start-game">Erste Runde starten</button>
      </div>
    </div>

    <div class="karte versteckt" id="game-panel">
      <h2 id="round-title">Runde</h2>
      <p id="game-info"></p>
      <p class="hinweis" id="phase-label"></p>
      <p class="ergebnis" id="host-result"></p>
      <div class="zeile">
        <button type="button" class="primary versteckt" id="next-round">Nächste Runde</button>
        <button type="button" class="danger" id="abort-round">Runde abbrechen</button>
        <button type="button" id="game-settings">Neu einrichten</button>
      </div>
      <h3>Punktestand</h3>
      <div class="spielerliste" id="scoreboard"></div>
    </div>

    <div class="karte versteckt" id="final-panel">
      <div class="winner">
        <h2>Siegerehrung</h2>
        <h2 id="final-title">Spiel beendet</h2>
        <p class="ergebnis" id="final-subtitle"></p>
        <button type="button" class="primary" id="final-new-game">Neues Spiel</button>
      </div>
      <h3>Endstand</h3>
      <div class="spielerliste" id="final-standings"></div>
      <h3>Auswertung</h3>
      <div class="statistik">
        <div><strong id="final-rounds">0 / 0</strong><span>Runden</span></div>
        <div><strong id="final-terms">0</strong><span>Begriffe abgerechnet</span></div>
        <div><strong id="final-points">0</strong><span>Mit Punkt</span></div>
        <div><strong id="final-without-point">0</strong><span>Ohne Punkt</span></div>
      </div>
      <h3>Rundenübersicht</h3>
      <div class="spielerliste" id="final-round-summary"></div>
      <h3>Begriffsverlauf</h3>
      <div class="spielerliste verlauf" id="final-history"></div>
    </div>
    <p class="fuss">Ein Gerät, 1 bis 8 Spieler, zwei Spielmodi und Host-Punktevergabe. Keine Mehrgeräte-Synchronisation.</p>
  </section>

  <section id="drawer-view" class="versteckt">
    <div class="karte">
      <h2 id="drawer-name">Zeichner</h2>
      <div class="begriff versteckt" id="term"></div>
      <div class="brett-rahmen">
        <canvas id="board" width="640" height="640" aria-label="Zeichenfläche mit 32 mal 32 Pixeln"></canvas>
      </div>
      <div class="werkzeuge" aria-label="Zeichenwerkzeuge">
        <button type="button" id="tool-pen" class="aktiv" aria-label="Stift" title="Stift">
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4 20l4.2-1 10.6-10.6a2.1 2.1 0 0 0-3-3L5.2 16 4 20z"/><path d="M13.8 7.4l3 3"/></svg>
        </button>
        <button type="button" id="tool-eraser" aria-label="Radierer" title="Radierer">
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4 16l8-8 6 6-6 6H8l-4-4z"/><path d="M10 10l6 6M8 20h12"/></svg>
        </button>
        <button type="button" id="tool-fill" aria-label="Fläche füllen" title="Fläche füllen">
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M5 11l7-7 7 7-7 7-7-7z"/><path d="M8 8l7 7"/><path d="M19 15s-2 2.2-2 3.5a2 2 0 0 0 4 0C21 17.2 19 15 19 15z"/></svg>
        </button>
        <button type="button" id="tool-clear" aria-label="Leeren" title="Leeren">
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4 7h16M9 7V4h6v3M6 7l1 14h10l1-14M10 11v6M14 11v6"/></svg>
        </button>
      </div>
      <div class="feld" style="margin-top:16px">
        <span class="label">Farbe für neue Striche und Füllungen; vorhandene Pixel bleiben unverändert</span>
        <div class="farben" id="colors" aria-label="Zeichenfarbe auswählen"></div>
      </div>
      <div class="zeile" id="drawing-actions" style="justify-content:center">
        <button type="button" class="success" id="correct">Richtig</button>
        <button type="button" id="skip">Überspringen</button>
      </div>
      <p class="ergebnis" id="drawer-result"></p>
      <p class="hinweis" id="drawer-hint"></p>
    </div>
  </section>

  <section id="score-panel" class="karte wertung versteckt" aria-live="polite">
    <h2>Punkt vergeben</h2>
    <p id="score-term" class="ergebnis"></p>
    <div id="score-players" class="spielerliste"></div>
    <button type="button" id="no-point">Ohne Punkt weiter</button>
  </section>
</main>

<div class="countdown versteckt" id="countdown" role="status" aria-live="polite">
  <div>
    <div id="countdown-round"></div>
    <div class="hinweis">Wer zeichnet? Gerät bitte weitergeben.</div>
    <div class="gross" id="countdown-name"></div>
    <div class="zahl" id="countdown-clock">0:05</div>
  </div>
</div>

<script>
(() => {
  "use strict";
  const N = 32, PIX = N * N, COUNTDOWN_SECONDS = 5, TERM_RESULT_MS = 1500, SEND_MS = 250;
  const CHUNK_SIZE = 128, CHUNK_COUNT = PIX / CHUNK_SIZE;
  const TERMS = [
    // Tiere
    "Katze", "Hund", "Fisch", "Vogel", "Schaf", "Kuh", "Schwein", "Maus", "Frosch", "Ente",
    // Natur und Wetter
    "Baum", "Blume", "Sonne", "Mond", "Stern", "Wolke", "Regenbogen", "Schneemann", "Pilz", "Berg",
    // Fahrzeuge
    "Auto", "Bus", "Boot", "Schiff", "Flugzeug", "Fahrrad", "Zug", "Rakete", "Traktor", "U-Boot",
    // Essen
    "Pizza", "Kuchen", "Eis", "Apfel", "Banane", "Brot", "Keks", "Karotte", "Erdbeere", "Melone",
    // Haus und Alltag
    "Haus", "Uhr", "Brille", "Hut", "Schuh", "Ball", "Krone", "Kerze", "Tür", "Bett",
    // Figuren und Symbole
    "Gespenst", "Roboter", "Herz", "Blitz", "Pirat", "Alien", "Clown", "Hexe", "Flagge", "Feuer"
  ];
  const COLORS = [
    { name: "Weiß", value: "#ffffff" }, { name: "Rot", value: "#ff3b30" },
    { name: "Orange", value: "#ff9500" }, { name: "Gelb", value: "#ffd60a" },
    { name: "Grün", value: "#34c759" }, { name: "Cyan", value: "#00e5ff" },
    { name: "Blau", value: "#0a84ff" }, { name: "Lila", value: "#bf5af2" }
  ];
  const PHASES = {
    setup: "Einrichtung", countdown: "Start-Countdown", drawing: "Begriff zeichnen",
    score: "Punkt vergeben", termResult: "Nächster Begriff",
    turnResult: "Zeichnerwechsel", result: "Rundenende"
  };
  const OUTCOME_LABELS = {
    point: "Punkt vergeben", noPoint: "Ohne Punkt", skipped: "Übersprungen",
    timeout: "Zeit abgelaufen", aborted: "Abgebrochen"
  };
  const $ = (id) => document.getElementById(id);
  const board = $("board");
  const ctx = board.getContext("2d");
  const state = {
    view: "host", phase: "setup", players: [], teams: [], playMode: "free",
    roundSeconds: 30, totalRounds: 1, round: 0, drawer: 0, turn: 0,
    term: "", termInTurn: 0, turnDeadline: 0, phaseDeadline: 0,
    result: "", gameOver: false, scoreEvents: [], termHistory: []
  };
  // 0 bedeutet leer, 1 bis 8 verweisen auf COLORS. Dadurch behält jedes
  // Pixel seine eigene Farbe, auch wenn später eine andere Farbe gewählt wird.
  let pixels = new Uint8Array(PIX);
  let termDeck = [];
  let lastTerm = "";
  let tool = "pen";
  let color = 1;
  let drawing = false;
  let lastCell = -1;
  let panelConnected = false;
  let sending = false;
  let sendPending = false;
  let sendTimer = null;
  let lastSend = 0;
  let nextPlayerId = 1;
  let nextTeamId = 1;
  const colorButtons = [];

  function formatClock(totalSeconds) {
    const safe = Math.max(0, Math.ceil(totalSeconds));
    return Math.floor(safe / 60) + ":" + String(safe % 60).padStart(2, "0");
  }
  function formatDuration(totalSeconds) {
    const safe = Math.max(0, Math.round(totalSeconds));
    const minutes = Math.floor(safe / 60), seconds = safe % 60;
    return minutes > 0 ? minutes + " Min. " + seconds + " Sek." : seconds + " Sek.";
  }
  function plannedSeconds() {
    return state.totalRounds * state.players.length * (state.roundSeconds + COUNTDOWN_SECONDS);
  }
  function resetTermDeck() {
    termDeck = TERMS.slice();
    for (let i = termDeck.length - 1; i > 0; i -= 1) {
      const j = Math.floor(Math.random() * (i + 1));
      const swap = termDeck[i];
      termDeck[i] = termDeck[j];
      termDeck[j] = swap;
    }
    // pickNextTerm entnimmt vom Ende. Ein neuer Stapel darf deshalb nicht
    // mit dem zuletzt ausgegebenen Begriff beginnen, auch nicht an der
    // Grenze zwischen zwei Zeichnerzügen oder Runden.
    if (termDeck.length > 1 && termDeck[termDeck.length - 1] === lastTerm) {
      const swap = termDeck[0];
      termDeck[0] = termDeck[termDeck.length - 1];
      termDeck[termDeck.length - 1] = swap;
    }
  }
  function pickNextTerm() {
    if (termDeck.length === 0) resetTermDeck();
    const next = termDeck.pop();
    lastTerm = next;
    return next;
  }
  function playerById(id) {
    return state.players.find((player) => player.id === id) || null;
  }
  function teamById(id) {
    return state.teams.find((team) => team.id === id) || null;
  }
  function currentDrawer() { return state.players[state.drawer] || null; }
  function currentDrawerName() {
    const drawer = currentDrawer();
    return drawer ? drawer.name : "Unbekannt";
  }
  function teamName(id) {
    const team = teamById(id);
    return team ? team.name : "Kein Team";
  }
  function timeLeft() { return state.turnDeadline ? Math.max(0, Math.ceil((state.turnDeadline - Date.now()) / 1000)) : 0; }

  function getEligibleScorers() {
    const drawer = currentDrawer();
    if (!drawer) return [];
    return state.players.filter((player) => {
      if (player.id === drawer.id) return false;
      if (state.playMode === "free") return true;
      return Boolean(drawer.teamId && player.teamId === drawer.teamId);
    });
  }

  function getScoreTarget(player) {
    if (state.playMode === "free") return { targetType: "player", targetId: player.id };
    if (!player.teamId || !teamById(player.teamId)) return null;
    return { targetType: "team", targetId: player.teamId };
  }

  function getStandings() {
    const standings = state.playMode === "teams"
      ? state.teams.map((team) => {
        const members = state.players.filter((player) => player.teamId === team.id);
        return {
          id: team.id,
          name: team.name,
          score: state.scoreEvents.filter((event) => event.targetType === "team" && event.targetId === team.id).length,
          memberNames: members.map((player) => player.name)
        };
      }).filter((entry) => entry.memberNames.length > 0)
      : state.players.map((player) => ({
        id: player.id,
        name: player.name,
        score: state.scoreEvents.filter((event) => event.targetType === "player" && event.targetId === player.id).length,
        memberNames: []
      }));
    return standings.sort((a, b) => b.score - a.score || a.name.localeCompare(b.name, "de"));
  }

  function getPlacement(standings, index) {
    const score = standings[index] ? standings[index].score : 0;
    return 1 + standings.filter((entry) => entry.score > score).length;
  }

  function getWinners(standings) {
    const highestScore = standings.length > 0 ? standings[0].score : 0;
    return highestScore > 0 ? standings.filter((entry) => entry.score === highestScore) : [];
  }

  function setStatus(text, kind) {
    const element = $("send-status");
    element.textContent = text;
    element.classList.toggle("ok", kind === "ok");
    element.classList.toggle("fehler", kind === "fehler");
  }

  function showSetupError(message) {
    const element = $("setup-error");
    element.textContent = message;
    element.classList.toggle("versteckt", !message);
  }

  function editableNameLabel(currentName, onRename, kind) {
    const label = document.createElement("span");
    label.textContent = currentName;
    label.className = "editierbarer-name";
    label.tabIndex = 0;
    label.setAttribute("role", "button");
    label.title = "Doppelklick oder Doppeltipp zum Umbenennen";
    label.setAttribute("aria-label", kind + " " + currentName + ". Doppelklick, Doppeltipp oder Enter zum Umbenennen.");
    let started = false;
    const start = () => {
      if (started) return;
      started = true;
      const input = document.createElement("input");
      input.type = "text";
      input.maxLength = 24;
      input.value = currentName;
      input.className = "name-edit";
      input.setAttribute("aria-label", kind + " umbenennen");
      let finished = false;
      const finish = (save) => {
        if (finished) return;
        if (save) {
          const error = onRename(input.value);
          if (error) {
            showSetupError(error);
            input.focus();
            return;
          }
        }
        finished = true;
        renderSetup();
      };
      input.addEventListener("keydown", (event) => {
        if (event.key === "Enter") { event.preventDefault(); finish(true); }
        if (event.key === "Escape") { event.preventDefault(); finish(false); }
      });
      input.addEventListener("blur", () => finish(true));
      label.replaceWith(input);
      input.focus();
      input.select();
    };
    label.addEventListener("dblclick", start);
    let lastPointerTap = 0;
    label.addEventListener("pointerup", (event) => {
      if (event.pointerType === "mouse") return;
      const timestamp = Date.now();
      if (timestamp - lastPointerTap <= 350) {
        lastPointerTap = 0;
        start();
      } else {
        lastPointerTap = timestamp;
      }
    });
    label.addEventListener("keydown", (event) => {
      if (event.key === "Enter" || event.key === " ") {
        event.preventDefault();
        start();
      }
    });
    return label;
  }

  function renderSetup() {
    $("mode-free").classList.toggle("aktiv", state.playMode === "free");
    $("mode-teams").classList.toggle("aktiv", state.playMode === "teams");
    $("mode-free").setAttribute("aria-pressed", state.playMode === "free" ? "true" : "false");
    $("mode-teams").setAttribute("aria-pressed", state.playMode === "teams" ? "true" : "false");
    $("team-setup").classList.toggle("versteckt", state.playMode !== "teams");

    const list = $("players");
    list.innerHTML = "";
    if (state.players.length === 0) {
      const empty = document.createElement("p");
      empty.className = "hinweis";
      empty.textContent = "Noch keine Spieler angelegt. Trage oben einen Namen ein.";
      list.appendChild(empty);
    }
    state.players.forEach((player) => {
      const row = document.createElement("div");
      row.className = "spieler";
      const label = editableNameLabel(player.name, (value) => renamePlayer(player.id, value), "Spieler");
      row.appendChild(label);
      if (state.playMode === "teams") {
        const select = document.createElement("select");
        select.setAttribute("aria-label", "Team für " + player.name);
        const empty = document.createElement("option");
        empty.value = "";
        empty.textContent = "Team wählen";
        select.appendChild(empty);
        state.teams.forEach((team) => {
          const option = document.createElement("option");
          option.value = team.id;
          option.textContent = team.name;
          select.appendChild(option);
        });
        select.value = player.teamId || "";
        select.addEventListener("change", (event) => {
          player.teamId = event.target.value || null;
          showSetupError("");
        });
        row.appendChild(select);
      }
      const remove = document.createElement("button");
      remove.type = "button";
      remove.textContent = "Entfernen";
      remove.addEventListener("click", () => removePlayer(player.id));
      row.appendChild(remove);
      list.appendChild(row);
    });

    const teamList = $("teams");
    teamList.innerHTML = "";
    state.teams.forEach((team) => {
      const row = document.createElement("div");
      row.className = "spieler";
      const label = editableNameLabel(team.name, (value) => renameTeam(team.id, value), "Team");
      const remove = document.createElement("button");
      remove.type = "button";
      remove.textContent = "Entfernen";
      remove.addEventListener("click", () => removeTeam(team.id));
      row.appendChild(label);
      row.appendChild(remove);
      teamList.appendChild(row);
    });

    const select = $("drawer-select");
    select.innerHTML = "";
    state.players.forEach((player, index) => {
      const option = document.createElement("option");
      option.value = String(index);
      option.textContent = player.name;
      select.appendChild(option);
    });
    select.disabled = state.players.length === 0;
    select.value = state.players.length > 0 ? String(Math.min(state.drawer, state.players.length - 1)) : "";
    $("start-game").disabled = state.players.length === 0;
    $("round-seconds").value = String(state.roundSeconds);
    $("total-rounds").value = String(state.totalRounds);
    updatePlanned();
  }

  function updatePlanned() {
    state.roundSeconds = Math.max(10, Math.min(300, Number($("round-seconds").value) || 10));
    state.totalRounds = Math.max(1, Math.min(20, Math.round(Number($("total-rounds").value) || 1)));
    $("planned").textContent = "Geplante Dauer: ca. " + formatDuration(plannedSeconds()) +
      " bei " + state.players.length + (state.players.length === 1 ? " Spieler" : " Spielern") + ".";
  }

  function addPlayer() {
    const input = $("new-player");
    const name = input.value.trim();
    if (!name) return;
    if (state.players.length >= 8) { showSetupError("Der Hardwaretest unterstützt höchstens acht Spieler."); return; }
    if (state.players.some((entry) => entry.name.toLowerCase() === name.toLowerCase())) { showSetupError("Dieser Name ist bereits vorhanden."); return; }
    state.players.push({ id: "p" + nextPlayerId, name: name, teamId: null });
    nextPlayerId += 1;
    input.value = "";
    showSetupError("");
    renderSetup();
  }

  function removePlayer(id) {
    const index = state.players.findIndex((player) => player.id === id);
    if (index < 0) return;
    state.players.splice(index, 1);
    if (state.players.length === 0 || state.drawer >= state.players.length) state.drawer = 0;
    else if (index < state.drawer) state.drawer -= 1;
    showSetupError("");
    renderSetup();
  }

  function addTeam() {
    const input = $("new-team");
    const name = input.value.trim();
    if (!name) return;
    if (state.teams.length >= 4) { showSetupError("Der Hardwaretest unterstützt höchstens vier Teams."); return; }
    if (state.teams.some((entry) => entry.name.toLowerCase() === name.toLowerCase())) { showSetupError("Dieser Teamname ist bereits vorhanden."); return; }
    state.teams.push({ id: "t" + nextTeamId, name: name });
    nextTeamId += 1;
    input.value = "";
    showSetupError("");
    renderSetup();
  }

  function removeTeam(id) {
    state.teams = state.teams.filter((team) => team.id !== id);
    state.players.forEach((player) => { if (player.teamId === id) player.teamId = null; });
    showSetupError("");
    renderSetup();
  }

  function renamePlayer(id, value) {
    const name = value.trim();
    const player = playerById(id);
    if (!player) return "Der Spieler wurde nicht gefunden.";
    if (!name) return "Der Spielername darf nicht leer sein.";
    if (state.players.some((entry) => entry.id !== id && entry.name.toLowerCase() === name.toLowerCase())) {
      return "Dieser Spielername ist bereits vorhanden.";
    }
    player.name = name;
    showSetupError("");
    return "";
  }

  function renameTeam(id, value) {
    const name = value.trim();
    const team = teamById(id);
    if (!team) return "Das Team wurde nicht gefunden.";
    if (!name) return "Der Teamname darf nicht leer sein.";
    if (state.teams.some((entry) => entry.id !== id && entry.name.toLowerCase() === name.toLowerCase())) {
      return "Dieser Teamname ist bereits vorhanden.";
    }
    team.name = name;
    showSetupError("");
    return "";
  }

  function setPlayMode(mode) {
    if (state.phase !== "setup" || (mode !== "free" && mode !== "teams")) return;
    state.playMode = mode;
    state.scoreEvents = [];
    state.termHistory = [];
    showSetupError("");
    renderSetup();
    render();
  }

  function readSetup() {
    updatePlanned();
    state.drawer = state.players.length > 0
      ? Math.max(0, Math.min(state.players.length - 1, Number($("drawer-select").value) || 0))
      : 0;
    if (state.players.length < 1) return "Lege mindestens einen Spieler an.";
    if (state.players.some((player) => !player.name.trim())) return "Bitte für alle Spieler einen Namen eintragen.";
    if (state.playMode === "teams") {
      const represented = new Set(state.players.map((player) => player.teamId).filter(Boolean));
      if (represented.size < 2) return "Für den Teammodus werden mindestens zwei Teams mit Spielern benötigt.";
      if (state.players.some((player) => !player.teamId || !teamById(player.teamId))) return "Ordne jede Person einem vorhandenen Team zu.";
    }
    return "";
  }

  function buildColors() {
    const box = $("colors");
    COLORS.forEach((entry, colorIndex) => {
      const value = colorIndex + 1;
      const button = document.createElement("button");
      button.type = "button";
      button.className = "farbe" + (value === color ? " aktiv" : "");
      button.style.backgroundColor = entry.value;
      button.title = entry.name;
      button.setAttribute("aria-label", "Zeichenfarbe " + entry.name);
      button.setAttribute("aria-pressed", value === color ? "true" : "false");
      button.addEventListener("click", () => {
        if (state.phase !== "drawing") return;
        color = value;
        colorButtons.forEach((item, index) => {
          const active = index + 1 === color;
          item.classList.toggle("aktiv", active);
          item.setAttribute("aria-pressed", active ? "true" : "false");
        });
      });
      colorButtons.push(button);
      box.appendChild(button);
    });
  }

  function setView(view) {
    if (state.gameOver && state.phase === "result") view = "host";
    state.view = view === "drawer" ? "drawer" : "host";
    render();
  }

  function clearPixels() {
    pixels = new Uint8Array(PIX);
    drawing = false;
    lastCell = -1;
    drawBoard();
    requestSend(true);
  }

  function startGame() {
    if (state.phase !== "setup") return;
    const error = readSetup();
    if (error) { showSetupError(error); return; }
    termDeck = [];
    lastTerm = "";
    state.round = 0;
    state.turn = 0;
    state.term = "";
    state.termInTurn = 0;
    state.scoreEvents = [];
    state.termHistory = [];
    state.gameOver = false;
    state.result = "";
    showSetupError("");
    startRound();
  }

  function startRound() {
    if (state.players.length === 0 || state.gameOver) return;
    if (state.phase !== "setup" && state.phase !== "result") return;
    if (state.round >= state.totalRounds) {
      state.gameOver = true;
      state.phase = "result";
      state.view = "host";
      state.result = "Die eingestellte Rundenanzahl ist erreicht.";
      render();
      return;
    }
    const nextRound = state.round + 1;
    if (nextRound > 1) state.drawer = (state.drawer + 1) % state.players.length;
    state.round = nextRound;
    state.turn = 0;
    startTurn();
  }

  function startTurn() {
    state.termInTurn = 1;
    state.term = pickNextTerm();
    state.result = "";
    state.phase = "countdown";
    state.phaseDeadline = Date.now() + COUNTDOWN_SECONDS * 1000;
    state.turnDeadline = 0;
    state.view = "drawer";
    clearPixels();
    render();
  }

  function beginNextTerm() {
    if (state.phase !== "termResult") return;
    const nextTerm = pickNextTerm();
    state.term = nextTerm;
    state.termInTurn += 1;
    state.result = "";
    state.phase = "drawing";
    state.phaseDeadline = state.turnDeadline;
    clearPixels();
    render();
  }

  function recordTerm(outcome, playerId) {
    const drawer = currentDrawer();
    state.termHistory.push({
      round: state.round,
      turn: state.turn + 1,
      term: state.term,
      drawerId: drawer ? drawer.id : null,
      outcome: outcome,
      playerId: playerId || null
    });
  }

  function openScoring() {
    if (state.phase !== "drawing") return;
    // Auch nach Zeitablauf bleibt der aktuelle Begriff bewertbar. Der Host
    // kann einen Punkt vergeben oder ausdrücklich ohne Punkt fortfahren.
    drawing = false;
    lastCell = -1;
    state.phase = "score";
    state.result = "";
    render();
  }

  function awardPoint(playerId) {
    if (state.phase !== "score") return false;
    const player = playerById(playerId);
    if (!player || !getEligibleScorers().some((entry) => entry.id === playerId)) return false;
    const target = getScoreTarget(player);
    if (!target) return false;
    const drawer = currentDrawer();
    state.scoreEvents.push({
      targetType: target.targetType,
      targetId: target.targetId,
      playerId: player.id,
      drawerId: drawer ? drawer.id : null,
      term: state.term,
      round: state.round,
      turn: state.turn + 1
    });
    recordTerm("point", player.id);
    const targetName = target.targetType === "team" ? teamName(target.targetId) : player.name;
    advanceAfterTerm(targetName + " erhält 1 Punkt" + (target.targetType === "team" ? " für " + player.name : "") + ".");
    return true;
  }

  function noPoint() {
    if (state.phase !== "score") return;
    const expired = state.turnDeadline > 0 && Date.now() >= state.turnDeadline;
    recordTerm(expired ? "timeout" : "noPoint", null);
    advanceAfterTerm(expired ? "Zeit abgelaufen. Kein Punkt vergeben." : "Richtig bestätigt, aber kein Punkt vergeben.");
  }

  function skipTerm() {
    if (state.phase !== "drawing") return;
    if (Date.now() >= state.turnDeadline) {
      finishTurn("Die Zeichenzeit ist abgelaufen.", true);
      return;
    }
    recordTerm("skipped", null);
    advanceAfterTerm("Begriff übersprungen. Kein Punkt.");
  }

  function advanceAfterTerm(message) {
    if (Date.now() >= state.turnDeadline) {
      finishTurn(message + " Die Zeichenzeit ist abgelaufen.", false);
      return;
    }
    state.result = message;
    state.phase = "termResult";
    state.phaseDeadline = Date.now() + TERM_RESULT_MS;
    clearPixels();
    render();
  }

  function finishTurn(message, recordCurrent) {
    if (state.phase === "setup" || state.phase === "result" || state.phase === "turnResult") return;
    if (recordCurrent && (state.phase === "drawing" || state.phase === "score")) {
      recordTerm(state.phase === "score" ? "noPoint" : "timeout", null);
    }
    const hasNextDrawer = state.turn + 1 < state.players.length;
    const nextDrawer = state.players[(state.drawer + 1) % state.players.length];
    state.result = message + (hasNextDrawer && nextDrawer ? " Nächster Zeichner: " + nextDrawer.name + "." : "");
    state.phase = "turnResult";
    state.phaseDeadline = Date.now() + TERM_RESULT_MS;
    state.turnDeadline = 0;
    clearPixels();
    render();
  }

  function advanceDrawer() {
    if (state.phase !== "turnResult") return;
    if (state.turn + 1 < state.players.length) {
      state.turn += 1;
      state.drawer = (state.drawer + 1) % state.players.length;
      startTurn();
      return;
    }
    endRound("Alle Spieler waren in dieser Runde an der Reihe.", false);
  }

  function endRound(message, recordCurrent) {
    if (state.phase === "setup" || state.phase === "result") return;
    if (recordCurrent && (state.phase === "drawing" || state.phase === "score")) recordTerm("aborted", null);
    state.gameOver = state.round >= state.totalRounds;
    state.phase = "result";
    state.result = message + (state.gameOver ? " Das Spiel ist beendet." : " Die nächste Runde kann gestartet werden.");
    state.turnDeadline = 0;
    state.phaseDeadline = 0;
    drawing = false;
    lastCell = -1;
    if (state.gameOver) state.view = "host";
    clearPixels();
    render();
  }

  function openSettings() {
    const clearPanel = state.phase !== "setup";
    state.phase = "setup";
    state.view = "host";
    state.round = 0;
    state.turn = 0;
    state.term = "";
    state.termInTurn = 0;
    termDeck = [];
    lastTerm = "";
    state.turnDeadline = 0;
    state.phaseDeadline = 0;
    state.result = "";
    state.gameOver = false;
    state.scoreEvents = [];
    state.termHistory = [];
    drawing = false;
    lastCell = -1;
    pixels = new Uint8Array(PIX);
    drawBoard();
    if (clearPanel) requestSend(true);
    showSetupError("");
    renderSetup();
    render();
  }

  function tick() {
    const now = Date.now();
    if (state.phase === "countdown" && now >= state.phaseDeadline) {
      state.phase = "drawing";
      state.turnDeadline = now + state.roundSeconds * 1000;
      state.phaseDeadline = state.turnDeadline;
      state.result = "";
      render();
      return;
    }
    if (state.phase === "drawing" && now >= state.turnDeadline) {
      openScoring();
      return;
    }
    if (state.phase === "termResult" && now >= state.phaseDeadline) {
      if (now >= state.turnDeadline) finishTurn("Die Zeichenzeit von " + currentDrawerName() + " ist abgelaufen.", false);
      else beginNextTerm();
      return;
    }
    if (state.phase === "turnResult" && now >= state.phaseDeadline) {
      advanceDrawer();
      return;
    }
    if (state.phase === "countdown" || state.phase === "drawing" || state.phase === "termResult") renderClocks();
  }

  function renderClocks() {
    const active = state.phase === "drawing" || state.phase === "termResult";
    $("timer").classList.toggle("versteckt", !active);
    if (active) $("timer").textContent = formatClock(timeLeft());
    const counting = state.phase === "countdown";
    $("countdown").classList.toggle("versteckt", !counting);
    if (counting) {
      $("countdown-round").textContent = "Runde " + state.round + " / " + state.totalRounds +
        " · Zug " + (state.turn + 1) + " / " + state.players.length;
      $("countdown-name").textContent = currentDrawerName();
      $("countdown-clock").textContent = formatClock((state.phaseDeadline - Date.now()) / 1000);
    }
  }

  function renderScoreboard() {
    const box = $("scoreboard");
    box.innerHTML = "";
    const standings = getStandings();
    if (standings.length === 0) {
      const empty = document.createElement("p");
      empty.className = "hinweis";
      empty.textContent = "Noch keine Wertung.";
      box.appendChild(empty);
      return;
    }
    standings.forEach((entry) => {
      const row = document.createElement("div");
      row.className = "spieler";
      const label = document.createElement("span");
      label.textContent = entry.name + (entry.memberNames.length > 0 ? " (" + entry.memberNames.join(", ") + ")" : "");
      const points = document.createElement("span");
      points.className = "points";
      points.textContent = entry.score + (entry.score === 1 ? " Punkt" : " Punkte");
      row.appendChild(label);
      row.appendChild(points);
      box.appendChild(row);
    });
  }

  function renderScorePanel() {
    const panel = $("score-panel");
    if (state.phase !== "score") return;
    const expired = state.turnDeadline > 0 && Date.now() >= state.turnDeadline;
    $("score-term").textContent = (expired ? "Zeichenzeit abgelaufen. Der letzte Begriff ist noch bewertbar. " : "") +
      "Wer hat „" + state.term + "“ Erraten?";
    $("no-point").textContent = expired ? "Kein Punkt, Zug beenden" : "Ohne Punkt weiter";
    const list = $("score-players");
    list.innerHTML = "";
    const eligible = getEligibleScorers();
    if (eligible.length === 0) {
      const empty = document.createElement("p");
      empty.className = "hinweis";
      empty.textContent = state.playMode === "teams"
        ? "Niemand aus dem eigenen Team kann raten. Der Zeichner selbst erhält keinen Punkt."
        : "Es gibt keine andere Person, die einen Punkt erhalten kann.";
      list.appendChild(empty);
    }
    eligible.forEach((player) => {
      const button = document.createElement("button");
      button.type = "button";
      button.className = "success";
      button.textContent = player.name + (state.playMode === "teams" ? " · " + teamName(player.teamId) : "");
      button.addEventListener("click", () => awardPoint(player.id));
      list.appendChild(button);
    });
    panel.classList.remove("versteckt");
  }

  function renderFinalResult() {
    const standings = getStandings();
    const winners = getWinners(standings);
    $("final-title").textContent = winners.length === 0
      ? "Spiel beendet"
      : winners.length === 1 ? "Sieger: " + winners[0].name : "Gemeinsame Sieger";
    $("final-subtitle").textContent = winners.length === 0
      ? "Es wurde kein Punkt vergeben."
      : winners.length === 1
        ? winners[0].score + (winners[0].score === 1 ? " Punkt" : " Punkte")
        : winners.map((entry) => entry.name).join(", ");

    const standingList = $("final-standings");
    standingList.innerHTML = "";
    standings.forEach((entry, index) => {
      const row = document.createElement("div");
      row.className = "spieler";
      const label = document.createElement("span");
      label.textContent = "Platz " + getPlacement(standings, index) + " · " + entry.name +
        (entry.memberNames.length > 0 ? " (" + entry.memberNames.join(", ") + ")" : "");
      const points = document.createElement("span");
      points.className = "points";
      points.textContent = entry.score + (entry.score === 1 ? " Punkt" : " Punkte");
      row.appendChild(label);
      row.appendChild(points);
      standingList.appendChild(row);
    });

    $("final-rounds").textContent = state.round + " / " + state.totalRounds;
    $("final-terms").textContent = String(state.termHistory.length);
    $("final-points").textContent = String(state.scoreEvents.length);
    $("final-without-point").textContent = String(state.termHistory.filter((entry) => entry.outcome !== "point").length);

    const roundList = $("final-round-summary");
    roundList.innerHTML = "";
    for (let roundNumber = 1; roundNumber <= state.round; roundNumber += 1) {
      const row = document.createElement("div");
      row.className = "spieler";
      const terms = state.termHistory.filter((entry) => entry.round === roundNumber).length;
      const points = state.scoreEvents.filter((entry) => entry.round === roundNumber).length;
      row.textContent = "Runde " + roundNumber + ": " + terms + " Begriffe · " + points + " Punkte";
      roundList.appendChild(row);
    }

    const history = $("final-history");
    history.innerHTML = "";
    if (state.termHistory.length === 0) {
      const empty = document.createElement("p");
      empty.className = "hinweis";
      empty.textContent = "Es wurden keine Begriffe abgerechnet.";
      history.appendChild(empty);
    }
    state.termHistory.slice().reverse().forEach((record) => {
      const row = document.createElement("div");
      row.className = "spieler";
      const label = document.createElement("span");
      const player = playerById(record.playerId);
      const target = record.outcome === "point" && player
        ? state.playMode === "teams" ? teamName(player.teamId) : player.name
        : OUTCOME_LABELS[record.outcome] || record.outcome;
      label.textContent = "Runde " + record.round + ", Zug " + record.turn + " · " + record.term + " · " + target;
      row.appendChild(label);
      history.appendChild(row);
    });
  }

  function render() {
    const setup = state.phase === "setup";
    const final = state.gameOver && state.phase === "result";
    const effectiveView = final ? "host" : state.view;
    $("host-view").classList.toggle("versteckt", effectiveView !== "host");
    $("drawer-view").classList.toggle("versteckt", effectiveView !== "drawer");
    $("view-host").classList.toggle("aktiv", effectiveView === "host");
    $("view-drawer").classList.toggle("aktiv", effectiveView === "drawer");
    $("view-drawer").disabled = final;
    $("setup-panel").classList.toggle("versteckt", !setup);
    $("game-panel").classList.toggle("versteckt", setup || final);
    $("final-panel").classList.toggle("versteckt", !final);
    $("score-panel").classList.toggle("versteckt", state.phase !== "score");
    $("round-title").textContent = "Runde " + state.round + " / " + state.totalRounds;
    $("game-info").textContent = "Zeichner: " + currentDrawerName() + " · Zug " + (state.turn + 1) + " / " + state.players.length +
      " · Begriff " + state.termInTurn + " · Gesamtdauer: ca. " + formatDuration(plannedSeconds());
    $("phase-label").textContent = final ? "Spiel beendet" : PHASES[state.phase];
    $("host-result").textContent = state.phase === "termResult" || state.phase === "turnResult" || state.phase === "result" ? state.result : "";
    $("next-round").classList.toggle("versteckt", !(state.phase === "result" && !state.gameOver));
    $("abort-round").disabled = setup || state.phase === "result";
    $("game-settings").textContent = state.gameOver ? "Neues Spiel" : "Neu einrichten";
    $("drawer-name").textContent = currentDrawerName();
    const showTerm = state.phase === "drawing" || state.phase === "score";
    $("term").classList.toggle("versteckt", !showTerm);
    $("term").textContent = showTerm ? state.term : "";
    $("drawer-result").textContent = state.phase === "termResult" || state.phase === "turnResult" || state.phase === "result" ? state.result : "";
    $("drawer-hint").textContent = setup ? "Noch nicht gestartet." : state.phase === "drawing" ? "" : PHASES[state.phase];
    const canDraw = state.phase === "drawing";
    $("drawing-actions").classList.toggle("versteckt", !canDraw);
    ["tool-pen", "tool-eraser", "tool-fill", "tool-clear", "correct", "skip"].forEach((id) => { $(id).disabled = !canDraw; });
    colorButtons.forEach((button) => { button.disabled = !canDraw; });
    board.classList.toggle("nicht-aktiv", !canDraw);
    renderScoreboard();
    if (state.phase === "score") renderScorePanel();
    if (final) renderFinalResult();
    renderClocks();
    drawBoard();
  }

  function drawBoard() {
    const size = board.width, cell = size / N, bevel = Math.max(1, cell * .14);
    ctx.clearRect(0, 0, size, size);
    ctx.fillStyle = "#d9d5e6";
    ctx.fillRect(0, 0, size, size);
    for (let index = 0; index < PIX; index += 1) {
      const x = index % N, y = Math.floor(index / N), left = x * cell, top = y * cell;
      const value = pixels[index];
      const entry = value > 0 ? COLORS[value - 1] : null;
      const set = Boolean(entry);
      ctx.fillStyle = set ? entry.value : "#e8e4f0";
      ctx.fillRect(left, top, cell, cell);
      ctx.fillStyle = set ? "rgba(255,255,255,.32)" : "rgba(255,255,255,.46)";
      ctx.fillRect(left, top, cell, bevel);
      ctx.fillRect(left, top, bevel, cell);
      ctx.fillStyle = set ? "rgba(48,54,79,.18)" : "rgba(48,54,79,.08)";
      ctx.fillRect(left, top + cell - bevel, cell, bevel);
      ctx.fillRect(left + cell - bevel, top, bevel, cell);
    }
    ctx.strokeStyle = "rgba(255,255,255,.22)";
    ctx.lineWidth = 1;
    for (let i = 0; i <= N; i += 1) {
      const pos = i * cell;
      ctx.beginPath(); ctx.moveTo(pos, 0); ctx.lineTo(pos, size); ctx.stroke();
      ctx.beginPath(); ctx.moveTo(0, pos); ctx.lineTo(size, pos); ctx.stroke();
    }
  }

  function cellFromEvent(event) {
    const rect = board.getBoundingClientRect();
    const x = Math.floor(((event.clientX - rect.left) / rect.width) * N);
    const y = Math.floor(((event.clientY - rect.top) / rect.height) * N);
    if (x < 0 || x >= N || y < 0 || y >= N) return -1;
    return y * N + x;
  }

  function paintLine(start, target, value) {
    let x0 = start % N, y0 = Math.floor(start / N);
    const x1 = target % N, y1 = Math.floor(target / N);
    const dx = Math.abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const dy = -Math.abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    let error = dx + dy;
    for (;;) {
      pixels[y0 * N + x0] = value;
      if (x0 === x1 && y0 === y1) break;
      const doubled = 2 * error;
      if (doubled >= dy) { error += dy; x0 += sx; }
      if (doubled <= dx) { error += dx; y0 += sy; }
    }
  }

  function floodFill(start, value) {
    if (start < 0 || start >= PIX) return false;
    const old = pixels[start];
    if (old === value) return false;
    const stack = [start];
    while (stack.length) {
      const index = stack.pop();
      if (pixels[index] !== old) continue;
      pixels[index] = value;
      const x = index % N, y = Math.floor(index / N);
      if (x > 0) stack.push(index - 1);
      if (x < N - 1) stack.push(index + 1);
      if (y > 0) stack.push(index - N);
      if (y < N - 1) stack.push(index + N);
    }
    return true;
  }

  function pixelsChanged(immediate) {
    drawBoard();
    requestSend(immediate);
  }

  board.addEventListener("pointerdown", (event) => {
    if (state.phase !== "drawing" || Date.now() >= state.turnDeadline) return;
    const cell = cellFromEvent(event);
    if (cell < 0) return;
    board.setPointerCapture(event.pointerId);
    lastCell = -1;
    if (tool === "fill") {
      drawing = false;
      if (floodFill(cell, color)) pixelsChanged(true);
    } else {
      drawing = true;
      const value = tool === "eraser" ? 0 : color;
      pixels[cell] = value;
      lastCell = cell;
      pixelsChanged(false);
    }
    event.preventDefault();
  });
  board.addEventListener("pointermove", (event) => {
    if (!drawing || state.phase !== "drawing" || Date.now() >= state.turnDeadline || tool === "fill") return;
    const cell = cellFromEvent(event);
    if (cell < 0) { lastCell = -1; return; }
    const value = tool === "eraser" ? 0 : color;
    if (lastCell < 0) pixels[cell] = value;
    else paintLine(lastCell, cell, value);
    lastCell = cell;
    pixelsChanged(false);
    event.preventDefault();
  });
  function drawEnd() {
    if (!drawing) return;
    drawing = false;
    lastCell = -1;
    if (state.phase === "drawing") requestSend(true);
  }
  board.addEventListener("pointerup", drawEnd);
  board.addEventListener("pointercancel", drawEnd);

  function selectTool(next) {
    tool = next;
    ["pen", "eraser", "fill"].forEach((name) => $("tool-" + name).classList.toggle("aktiv", name === tool));
  }
  $("tool-pen").addEventListener("click", () => selectTool("pen"));
  $("tool-eraser").addEventListener("click", () => selectTool("eraser"));
  $("tool-fill").addEventListener("click", () => selectTool("fill"));
  $("tool-clear").addEventListener("click", () => {
    if (state.phase !== "drawing") return;
    pixels = new Uint8Array(PIX);
    pixelsChanged(true);
  });
  $("correct").addEventListener("click", openScoring);
  $("skip").addEventListener("click", skipTerm);
  $("no-point").addEventListener("click", noPoint);

  function encode(bytes) {
    let binary = "";
    for (let i = 0; i < bytes.length; i += 1) binary += String.fromCharCode(bytes[i]);
    return btoa(binary).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
  }
  function encodeChunk(frame, index) {
    const start = index * CHUNK_SIZE;
    return encode(frame.slice(start, start + CHUNK_SIZE));
  }

  function requestSend(immediate) {
    sendPending = true;
    if (sending) return;
    if (sendTimer !== null && !immediate) return;
    if (sendTimer !== null) { clearTimeout(sendTimer); sendTimer = null; }
    const wait = immediate ? 0 : Math.max(0, SEND_MS - (Date.now() - lastSend));
    sendTimer = setTimeout(() => { sendTimer = null; sendLatest(); }, wait);
  }

  async function sendLatest() {
    if (sending) { sendPending = true; return; }
    if (!sendPending) return;
    sendPending = false;
    sending = true;
    const snapshot = pixels.slice();
    setStatus("Bild wird in acht Teilen an den Atom S3 übertragen …", "");
    try {
      for (let chunk = 0; chunk < CHUNK_COUNT; chunk += 1) {
        const last = chunk === CHUNK_COUNT - 1 ? "&last=1" : "";
        const response = await fetch("/pixelmaler/set?i=" + chunk + "&v=" + encodeChunk(snapshot, chunk) + last, { method: "POST", cache: "no-store" });
        if (!response.ok) throw new Error((await response.text()) || ("HTTP " + response.status));
      }
      setStatus("Bild an Atom S3 übertragen. Die Anzeige auf dem Panel bitte selbst kontrollieren.", "ok");
    } catch (error) {
      setStatus("Übertragung fehlgeschlagen: " + error.message, "fehler");
    } finally {
      sending = false;
      lastSend = Date.now();
      if (sendPending) requestSend(true);
    }
  }

  async function pollStatus() {
    try {
      const response = await fetch("/mal/status", { cache: "no-store" });
      if (!response.ok) throw new Error("HTTP " + response.status);
      const parts = (await response.text()).trim().split(/\s+/).map(Number);
      panelConnected = parts[0] === 1;
      $("punkt").classList.toggle("ok", panelConnected);
      $("verbindung").textContent = panelConnected ? "Panel verbunden" : "Panel nicht verbunden";
    } catch (error) {
      panelConnected = false;
      $("punkt").classList.remove("ok");
      $("verbindung").textContent = "Atom S3 nicht erreichbar";
    }
  }

  // Bestmoegliche Zoom-Sperre: Browser muessen diese Hinweise nicht alle
  // beachten. Einzelne Finger bleiben fuer Scrollen und Zeichnen unveraendert.
  function preventGestureZoom(event) { event.preventDefault(); }
  function preventMultiTouchZoom(event) {
    if (event.touches && event.touches.length > 1) event.preventDefault();
  }
  document.addEventListener("gesturestart", preventGestureZoom, { passive: false });
  document.addEventListener("gesturechange", preventGestureZoom, { passive: false });
  document.addEventListener("touchstart", preventMultiTouchZoom, { passive: false });
  document.addEventListener("touchmove", preventMultiTouchZoom, { passive: false });

  $("view-host").addEventListener("click", () => setView("host"));
  $("view-drawer").addEventListener("click", () => setView("drawer"));
  $("open-settings").addEventListener("click", openSettings);
  $("game-settings").addEventListener("click", openSettings);
  $("final-new-game").addEventListener("click", openSettings);
  $("mode-free").addEventListener("click", () => setPlayMode("free"));
  $("mode-teams").addEventListener("click", () => setPlayMode("teams"));
  $("add-player").addEventListener("click", addPlayer);
  $("new-player").addEventListener("keydown", (event) => { if (event.key === "Enter") addPlayer(); });
  $("add-team").addEventListener("click", addTeam);
  $("new-team").addEventListener("keydown", (event) => { if (event.key === "Enter") addTeam(); });
  $("round-seconds").addEventListener("input", updatePlanned);
  $("total-rounds").addEventListener("input", updatePlanned);
  $("drawer-select").addEventListener("change", (event) => { state.drawer = Number(event.target.value) || 0; });
  $("start-game").addEventListener("click", startGame);
  $("next-round").addEventListener("click", startRound);
  $("abort-round").addEventListener("click", () => endRound("Der Host hat die Runde abgebrochen.", true));
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) return;
    tick();
    if (state.phase === "drawing") requestSend(true);
  });

  buildColors();
  renderSetup();
  render();
  pollStatus();
  setInterval(pollStatus, 2500);
  setInterval(tick, 200);
})();
</script>
</body>
</html>
)PXM";

static constexpr size_t PIXELMALER_HTML_SIZE = sizeof(PIXELMALER_HTML) - 1;
