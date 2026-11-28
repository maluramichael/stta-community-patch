// Simuliert einen XP-Rechner mit TSC als QPC (Pentium 4, 3,2 GHz): QueryPerformanceFrequency liefert
// eine Frequenz über 2^31, QueryPerformanceCounter die echte Zeit, passend hochskaliert. Ersetzt die
// kernel32-Exporte für den ganzen Prozess (Exe, unsere DLL, D3D), die Zeit bleibt also stimmig.
// Aufruf über REA/Frida im Spawn-Modus, GAME_DIR anpassen.
'use strict';
const GAME_DIR = 'D:\\Games\\stta\\nvidia-dgv';
const FAKE_FREQ = 3200000000;
const k32 = Process.getModuleByName('kernel32.dll');
new NativeFunction(k32.getExportByName('SetCurrentDirectoryA'), 'int', ['pointer'])(Memory.allocAnsiString(GAME_DIR));
const qpcPtr = k32.getExportByName('QueryPerformanceCounter');
const qpfPtr = k32.getExportByName('QueryPerformanceFrequency');
const realQpc = new NativeFunction(qpcPtr, 'int', ['pointer']);
const realQpf = new NativeFunction(qpfPtr, 'int', ['pointer']);
const tmp = Memory.alloc(8);
realQpf(tmp);
const scale = FAKE_FREQ / tmp.readU64().toNumber();
Interceptor.replace(qpfPtr, new NativeCallback(p => { p.writeU64(FAKE_FREQ); return 1; }, 'int', ['pointer'], 'stdcall'));
Interceptor.replace(qpcPtr, new NativeCallback(p => {
  const t = Memory.alloc(8);
  realQpc(t);
  p.writeU64(Math.floor(t.readU64().toNumber() * scale));
  return 1;
}, 'int', ['pointer'], 'stdcall'));
send({ fakeQpc: true, freq: FAKE_FREQ, scale });
Process.setExceptionHandler(d => {
  send({ exception: d.type, address: d.address.toString(), module: (Process.findModuleByAddress(d.address) || {}).name });
  return false;
});
