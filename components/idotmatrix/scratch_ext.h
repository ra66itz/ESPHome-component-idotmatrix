#pragma once

// Scratch-Erweiterung (TurboWarp, unsandboxed) und kleine Anleitung dafuer.
// Das Panel liefert beides selbst aus:
//   GET /scratch                -> Anleitung (HTML)
//   GET /scratch/extension.js   -> Erweiterung (JavaScript)
// Die Erweiterung spricht die bestehende REST-Schnittstelle des Panels an
// (/api/text, /mal/set, /api/bright, /api/screen, /api/state).
// Reines HTML/CSS/JS, keine externen Abhaengigkeiten, laeuft offline am Geraet.

#include <cstddef>

static const char SCRATCH_INFO_HTML[] = R"SCRATCHPAGE(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Scratch mit dem Panel</title>
<style>
  body { font-family: system-ui, -apple-system, "Segoe UI", sans-serif; background: #f6f8fa; color: #1f2328;
         margin: 0; padding: 18px; line-height: 1.5; }
  main { max-width: 720px; margin: 0 auto; background: #fff; border: 1px solid #d0d7de; border-radius: 12px; padding: 20px 22px; }
  h1 { font-size: 22px; margin: 0 0 10px; }
  h2 { font-size: 17px; margin: 22px 0 8px; }
  p, li { font-size: 16px; }
  code, .url { font-family: ui-monospace, SFMono-Regular, Menlo, monospace; font-size: 15px; background: #f6f8fa;
               border: 1px solid #d0d7de; border-radius: 6px; padding: 2px 6px; word-break: break-all; }
  ol { padding-left: 22px; }
  ol li { margin-bottom: 10px; }
  a { color: #0969da; }
  .hinweis { background: #fff8dc; border: 1px solid #e6d27a; border-radius: 8px; padding: 10px 12px; margin: 14px 0; }
  table { border-collapse: collapse; margin: 6px 0; }
  td { border: 1px solid #d0d7de; padding: 4px 10px; font-size: 15px; }
</style>
</head>
<body>
<main>
  <h1>Mit Scratch auf das Panel</h1>
  <p>Scratch im Browser darf nicht mit Geräten zu Hause reden. Deshalb geht es mit
     <strong>TurboWarp Desktop</strong> (kostenlos, gleiche Blöcke wie Scratch) und einer kleinen
     Erweiterung, die das Panel selbst ausliefert.</p>

  <h2>So geht es</h2>
  <ol>
    <li>TurboWarp Desktop installieren: <a href="https://turbowarp.org/desktop" rel="noopener">turbowarp.org/desktop</a></li>
    <li>TurboWarp Desktop öffnen und ein neues Projekt anlegen.</li>
    <li>Erweiterungen öffnen (Schaltfläche unten links) und unten
        <strong>„Benutzerdefinierte Erweiterung über URL laden“</strong> anklicken.</li>
    <li>Diese Adresse eingeben: <span class="url" id="ext">/scratch/extension.js</span></li>
    <li>Jetzt gibt es die Blockkategorie <strong>iDotMatrix-Panel</strong>.</li>
  </ol>

  <div class="hinweis">
    Findet TurboWarp das Panel unter <code id="host">http://idotmatrix-panel.local</code> nicht,
    nimm die Adresse aus der Browser-Zeile, mit der du diese Seite geöffnet hast, und setze sie
    einmal mit dem Block <strong>Panel-Adresse ist [ ]</strong>.
  </div>

  <h2>Die Blöcke</h2>
  <ul>
    <li><strong>zeige Text [ ] in [Farbe]</strong> – schickt einen laufenden Text ans Display.</li>
    <li><strong>setze Pixel x [ ] y [ ] auf [an/aus]</strong> – malt in ein 32×32-Bild im Projekt.</li>
    <li><strong>leere das Bild</strong> – löscht das gemalte Bild.</li>
    <li><strong>zeige Bild in [Farbe]</strong> – schickt das gemalte Bild ans Display.</li>
    <li><strong>Helligkeit [ ] %</strong> und <strong>Bildschirm [an/aus]</strong>.</li>
    <li><strong>prüfe, ob das Panel antwortet</strong> und <strong>Panel antwortet?</strong> (Wahr/Falsch-Block).</li>
  </ul>

  <h2>Koordinaten des Bildes</h2>
  <table>
    <tr><td>x</td><td>0 = links … 31 = rechts</td></tr>
    <tr><td>y</td><td>0 = oben … 31 = unten</td></tr>
  </table>
  <p>Beispiel: Ein Quadrat in der Mitte sind alle Pixel mit x von 10 bis 21 und y von 10 bis 21.</p>
</main>
<script>
  document.getElementById('ext').textContent = location.origin + '/scratch/extension.js';
  document.getElementById('host').textContent = location.origin;
</script>
</body>
</html>
)SCRATCHPAGE";

static constexpr size_t SCRATCH_INFO_HTML_SIZE = sizeof(SCRATCH_INFO_HTML) - 1;

static const char SCRATCH_EXT_JS[] = R"SCRATCHJS(// iDotMatrix-Panel - Scratch-Erweiterung fuer TurboWarp Desktop (unsandboxed)
// Spricht die REST-Schnittstelle des ESP32-Panels an:
//   /api/text   - Text anzeigen (klassisch, Laufschrift)
//   /mal/set    - 32x32-Bild anzeigen (128 Byte, Base64url, Bit p = y*32+x)
//   /api/bright - Helligkeit
//   /api/screen - Bildschirm an/aus
//   /api/state  - Lebenszeichen (kind=idotmatrix)
(function (Scratch) {
  'use strict';

  if (!Scratch.extensions.unsandboxed) {
    throw new Error('Diese Erweiterung braucht TurboWarp Desktop (nicht scratch.mit.edu).');
  }

  var FARBEN = {
    'Weiß': [255, 255, 255],
    'Rot': [255, 60, 60],
    'Grün': [40, 220, 90],
    'Blau': [70, 130, 255],
    'Gelb': [255, 220, 0],
    'Orange': [255, 140, 0],
    'Lila': [180, 90, 255],
    'Regenbogen': 'rb'
  };
  var FARBNAMEN = Object.keys(FARBEN);
  var BILDFARBEN = FARBNAMEN.filter(function (n) { return FARBEN[n] !== 'rb'; });

  var STANDARD = 'http://idotmatrix-panel.local';

  class IDotMatrixPanel {
    constructor() {
      this.adresse = STANDARD;
      this.grid = new Uint8Array(32 * 32);
      this.erreichbar = false;
    }

    getInfo() {
      return {
        id: 'idotmatrix',
        name: 'iDotMatrix-Panel',
        color1: '#2ea043',
        color2: '#238636',
        color3: '#196c2e',
        blocks: [
          { blockType: Scratch.BlockType.LABEL, text: 'Text auf dem Display' },
          {
            opcode: 'text',
            blockType: Scratch.BlockType.COMMAND,
            text: 'zeige Text [TEXT] in [FARBE]',
            arguments: {
              TEXT: { type: Scratch.ArgumentType.STRING, defaultValue: 'Hallo' },
              FARBE: { type: Scratch.ArgumentType.STRING, menu: 'farbe', defaultValue: 'Rot' }
            }
          },
          { blockType: Scratch.BlockType.LABEL, text: 'Bild malen (32 x 32)' },
          {
            opcode: 'pixel',
            blockType: Scratch.BlockType.COMMAND,
            text: 'setze Pixel x [X] y [Y] auf [AN]',
            arguments: {
              X: { type: Scratch.ArgumentType.NUMBER, defaultValue: 15 },
              Y: { type: Scratch.ArgumentType.NUMBER, defaultValue: 15 },
              AN: { type: Scratch.ArgumentType.STRING, menu: 'anaus', defaultValue: 'an' }
            }
          },
          { opcode: 'clear', blockType: Scratch.BlockType.COMMAND, text: 'leere das Bild' },
          {
            opcode: 'bild',
            blockType: Scratch.BlockType.COMMAND,
            text: 'zeige Bild in [FARBE]',
            arguments: {
              FARBE: { type: Scratch.ArgumentType.STRING, menu: 'bildfarbe', defaultValue: 'Grün' }
            }
          },
          { blockType: Scratch.BlockType.LABEL, text: 'Panel' },
          {
            opcode: 'bright',
            blockType: Scratch.BlockType.COMMAND,
            text: 'Helligkeit [B] %',
            arguments: { B: { type: Scratch.ArgumentType.NUMBER, defaultValue: 70 } }
          },
          {
            opcode: 'screen',
            blockType: Scratch.BlockType.COMMAND,
            text: 'Bildschirm [S]',
            arguments: {
              S: { type: Scratch.ArgumentType.STRING, menu: 'bildschirm', defaultValue: 'an' }
            }
          },
          {
            opcode: 'setBase',
            blockType: Scratch.BlockType.COMMAND,
            text: 'Panel-Adresse ist [URL]',
            arguments: {
              URL: { type: Scratch.ArgumentType.STRING, defaultValue: STANDARD }
            }
          },
          { opcode: 'base', blockType: Scratch.BlockType.REPORTER, text: 'Panel-Adresse' },
          { opcode: 'check', blockType: Scratch.BlockType.COMMAND, text: 'prüfe, ob das Panel antwortet' },
          { opcode: 'ok', blockType: Scratch.BlockType.BOOLEAN, text: 'Panel antwortet?' }
        ],
        menus: {
          farbe: { acceptReporters: true, items: FARBNAMEN },
          bildfarbe: { acceptReporters: true, items: BILDFARBEN },
          anaus: { acceptReporters: false, items: ['an', 'aus'] },
          bildschirm: { acceptReporters: false, items: ['an', 'aus'] }
        }
      };
    }

    // --- Netzwerk -----------------------------------------------------------

    async post(pfad, werte) {
      var teile = [];
      if (werte) {
        Object.keys(werte).forEach(function (k) {
          teile.push(k + '=' + encodeURIComponent(String(werte[k])));
        });
      }
      var adresse = this.adresse + pfad + (teile.length ? '?' + teile.join('&') : '');
      try {
        var antwort = await fetch(adresse, { method: 'POST' });
        this.erreichbar = antwort.ok;
        return antwort.ok;
      } catch (fehler) {
        this.erreichbar = false;
        return false;
      }
    }

    // --- Text ---------------------------------------------------------------

    text(args) {
      var wunsch = FARBEN[args.FARBE] || FARBEN['Rot'];
      var werte = { t: String(args.TEXT), render: 0, mode: 1, speed: 70, cmode: 1, r: 255, g: 255, b: 255 };
      if (wunsch === 'rb') {
        werte.cmode = 2; // Regenbogen-Verlauf
      } else {
        werte.r = wunsch[0];
        werte.g = wunsch[1];
        werte.b = wunsch[2];
      }
      return this.post('/api/text', werte);
    }

    // --- Bild ---------------------------------------------------------------

    pixel(args) {
      var x = Math.round(Number(args.X));
      var y = Math.round(Number(args.Y));
      if (isFinite(x) && isFinite(y) && x >= 0 && x < 32 && y >= 0 && y < 32) {
        this.grid[y * 32 + x] = args.AN === 'aus' ? 0 : 1;
      }
    }

    clear() {
      this.grid.fill(0);
    }

    async bild(args) {
      var wunsch = FARBEN[args.FARBE] || FARBEN['Grün'];
      if (wunsch === 'rb') {
        wunsch = FARBEN['Weiß'];
      }
      var bytes = new Uint8Array(128);
      for (var p = 0; p < 1024; p++) {
        if (this.grid[p]) {
          bytes[p >> 3] |= 1 << (p & 7);
        }
      }
      var roh = '';
      for (var i = 0; i < 128; i++) {
        roh += String.fromCharCode(bytes[i]);
      }
      var v = btoa(roh).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
      return this.post('/mal/set', { v: v, r: wunsch[0], g: wunsch[1], b: wunsch[2] });
    }

    // --- Panel --------------------------------------------------------------

    bright(args) {
      var b = Math.round(Number(args.B));
      if (!isFinite(b)) {
        b = 70;
      }
      b = Math.max(5, Math.min(100, b));
      return this.post('/api/bright', { b: b });
    }

    screen(args) {
      return this.post('/api/screen', { on: args.S === 'aus' ? 0 : 1 });
    }

    setBase(args) {
      var u = String(args.URL || '').trim();
      if (!u) {
        return;
      }
      if (!/^https?:\/\//i.test(u)) {
        u = 'http://' + u;
      }
      this.adresse = u.replace(/\/+$/, '');
      this.erreichbar = false;
    }

    base() {
      return this.adresse;
    }

    async check() {
      try {
        var antwort = await fetch(this.adresse + '/api/state');
        var text = await antwort.text();
        this.erreichbar = antwort.ok && text.indexOf('kind=idotmatrix') >= 0;
      } catch (fehler) {
        this.erreichbar = false;
      }
    }

    ok() {
      return this.erreichbar;
    }
  }

  Scratch.extensions.register(new IDotMatrixPanel());
})(Scratch);
)SCRATCHJS";

static constexpr size_t SCRATCH_EXT_JS_SIZE = sizeof(SCRATCH_EXT_JS) - 1;
