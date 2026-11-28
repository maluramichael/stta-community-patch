// Prototyp Maus-Fix für die Nvidia-Exe (SHA256 e0a4c8ad...): Der Spielcursor folgt dem Windows-Cursor.
// Das Spiel addiert rohe DirectInput-Deltas auf einen eigenen Cursor (BTINPUT-Gerät, Felder 0xa3/0xa4,
// Leseroutine 0x532e30). Auf heutigen Mäusen mit hoher DPI ist das unbedienbar. Nach jedem Lesen
// überschreibt dieses Skript die Cursorposition mit der Windows-Position im Spielfenster.
//
// Test-Steuerung ohne echte Eingaben: Steht in CONTROL eine Zeile "x y [klick]", wird stattdessen diese
// Position (Spielkoordinaten) gesetzt und bei "klick" ein Linksklick (ein Frame gedrückt) erzeugt.
// Die Datei wird nach dem Lesen geleert.
'use strict';
const GAME_DIR = 'D:\\Games\\stta\\nvidia-dgv';
const CONTROL = 'D:\\development\\projects\\re\\stta-community-patch\\work\\mouse-control.txt';

const k32 = Process.getModuleByName('kernel32.dll');
const u32 = Process.getModuleByName('user32.dll');
new NativeFunction(k32.getExportByName('SetCurrentDirectoryA'), 'int', ['pointer'])(Memory.allocAnsiString(GAME_DIR));
const getCursorPos = new NativeFunction(u32.getExportByName('GetCursorPos'), 'int', ['pointer']);
const screenToClient = new NativeFunction(u32.getExportByName('ScreenToClient'), 'int', ['pointer', 'pointer']);
const getClientRect = new NativeFunction(u32.getExportByName('GetClientRect'), 'int', ['pointer', 'pointer']);
const findWindow = new NativeFunction(u32.getExportByName('FindWindowA'), 'pointer', ['pointer', 'pointer']);
const deviceCount = new NativeFunction(ptr('0x5337f0'), 'int', []);
const deviceAt = new NativeFunction(ptr('0x5337a0'), 'pointer', ['int']);
const pt = Memory.alloc(8), rc = Memory.alloc(16);
const cls = Memory.allocAnsiString('Starship Troopers');
let hwnd = ptr(0), pending = null, releaseNext = false, frames = 0;

function readControl() {
  try {
    const t = File.readAllText(CONTROL).trim();
    if (!t) return;
    File.writeAllText(CONTROL, '');
    const [x, y, c] = t.split(/\s+/);
    pending = { x: parseInt(x), y: parseInt(y), click: c === 'klick' };
    send({ control: pending });
  } catch (e) { /* Datei fehlt: normaler Betrieb */ }
}
setInterval(readControl, 200);

Interceptor.attach(ptr('0x532e30'), {
  onLeave() {
    frames++;
    if (hwnd.isNull()) hwnd = findWindow(cls, ptr(0));
    for (let i = 0; i < deviceCount(); i++) {
      const d = deviceAt(i);
      if (d.isNull() || d.readS32() !== 1) continue;          // 1 = Maus
      const minX = d.add(0xab * 4).readS32(), minY = d.add(0xac * 4).readS32();
      const w = d.add(0xad * 4).readS32(), h = d.add(0xae * 4).readS32();
      let x, y;
      if (pending) {
        x = pending.x; y = pending.y;
        if (pending.click) { d.add(0x9f * 4).writeS32(1); d.add(0xa0 * 4).writeS32(1); releaseNext = true; }
        pending = null;
      } else if (releaseNext) {
        d.add(0x9f * 4).writeS32(0); d.add(0xa1 * 4).writeS32(1); releaseNext = false;
        continue;
      } else {
        if (hwnd.isNull() || !getCursorPos(pt)) continue;
        screenToClient(hwnd, pt); getClientRect(hwnd, rc);
        const cw = rc.add(8).readS32() || 1, ch = rc.add(12).readS32() || 1;
        x = Math.round(pt.readS32() * w / cw); y = Math.round(pt.add(4).readS32() * h / ch);
      }
      d.add(0xa3 * 4).writeS32(Math.max(minX, Math.min(minX + w - 1, minX + x)));
      d.add(0xa4 * 4).writeS32(Math.max(minY, Math.min(minY + h - 1, minY + y)));
    }
  }
});
send({ ready: true });
