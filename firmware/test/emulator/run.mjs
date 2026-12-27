// Runs the Deck's firmware in an emulated RP2040, from picking a brand to the BIOS.
//   npm install && node run.mjs path/to/bios-deck.elf
import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Board, KNOB, LEFT, RIGHT } from './board.mjs';

const elf = process.argv[2];
const only = process.argv[3];
const here = dirname(fileURLToPath(import.meta.url)), src = join(here, '..', '..', 'src');
const F2 = 0x3b, F12 = 0x45, DEL = 0x4c;

// The pictures the screens should show, drawn on this computer by the same code
const render = `/tmp/bios-deck-render-${process.pid}`;   // one each, so parts can run side by side
execFileSync('cc', ['-std=c11', `-I${src}`, join(here, '..', 'render.c'), ...['deck.c', 'brands.c', 'presets.c', 'screen.c'].map((f) => join(src, f)), '-o', render]);
const pictures = {};
const lines = execFileSync(render, { encoding: 'utf8' }).split('\n');
for (let i = 0; i + 32 < lines.length; i += 33) pictures[lines[i]] = lines.slice(i + 1, i + 33).join('\n') + '\n';

let failed = 0;
function check(ok, what, why = '') {
  console.log(`${ok ? 'ok   ' : 'FAIL '} ${what}${ok ? '' : `   ${why}`}`);
  if (!ok) failed++;
}
function shows(b, name, what) {
  let now = b.oled.picture();
  for (let i = 0; i < 40 && now !== pictures[name]; i++) { b.run(10); now = b.oled.picture(); }
  check(now === pictures[name], what, `the display doesn't show "${name}":\n${now}`);
}
const only_key = (typed, key) => typed.length > 0 && typed.every((t) => t.key === key);
const parts = {
  'the usual way, on the board as it was made (display wires swapped)'() {
    const b = new Board(elf);
    b.run(400);
    shows(b, 'menu-00', 'the menu');
    b.pc.find('windows');
    check(b.pc.device[0] === 18 && b.pc.device[8] === 0x09 && b.pc.device[9] === 0x12, 'Windows finds a USB device');
    check(b.pc.strings[0] === 'notthepotato' && b.pc.strings[1] === 'BIOS Deck' && /^[0-9A-F]{16}$/.test(b.pc.strings[2]),
      'its name is BIOS Deck, with a serial number', JSON.stringify(b.pc.strings));
    const itf = b.pc.config.slice(9, 18);
    check(b.pc.config[4] === 1 && itf[5] === 3 && itf[6] === 1 && itf[7] === 1, 'just a boot keyboard, nothing else', `${itf}`);
    check(b.pc.report.length === b.pc.config[25], 'the report descriptor is as long as announced');

    b.turn(6);
    shows(b, 'menu-06', '6 clicks to the right: DELL');
    b.turn(-7);
    shows(b, 'menu-19', '7 to the left: around the corner to the last one');
    b.turn(7, 2);
    shows(b, 'menu-06', 'and back, turned fast');
    b.run(2000);
    shows(b, 'menu-06-boot', 'its boot menu key shows too, by turns');
    b.press(KNOB);
    check(!b.oled.picture().includes('off'), 'a press on the knob');
    b.run(20000);
    check(b.pc.typed().length === 0, "ready, and nothing is typed into Windows in 20 s");
    const blue = b.led.slice(-200);
    check(blue.some((l) => l.value > 20) && blue.every((l) => (l.value & 0xffff00) === 0), 'the LED breathes blue', JSON.stringify(blue.slice(-3)));
    check(!b.ledTrouble, '... with the right pulses', b.ledTrouble);

    b.run(3000);   // the PC restarts
    b.pc.find('bios');
    b.pc.typed();
    b.run(10000);
    let t = b.pc.typed();
    check(only_key(t, F2) && t.length >= 72 && t.length <= 80, `the BIOS finds it: F2, ${t.length} times in 10 s`);
    check(t.every((x) => x.held > 40 && x.held < 90), 'each held for about 60 ms', JSON.stringify(t.find((x) => x.held < 40 || x.held > 90)));
    b.run(25000);
    t = b.pc.typed();
    check(!b.pc.stuck && b.ms - (t.at(-1)?.ms ?? 0) > 3000, 'stops after 30 s, with no key left down');
    shows(b, 'done', 'says so');
    b.run(8500);
    shows(b, 'menu-06', 'and goes back to the menu');
  },

  'Windows starts because the BIOS was missed'() {
    const b = new Board(elf, null, { display: 'straight' });
    b.run(300);
    shows(b, 'menu-00', 'a display with straight wires works too');
    b.pc.find('windows');
    b.press(LEFT);
    b.pc.find('bios');
    b.run(4000);
    const t = b.pc.typed(), del = t.filter((x) => x.key === DEL).length, f2 = t.filter((x) => x.key === F2).length;
    check(del > 12 && Math.abs(del - f2) <= 1 && t.length === del + f2, `NOT SURE: DEL and F2 by turns (${del}, ${f2})`);
    b.pc.find('windows');
    b.pc.typed();
    b.run(5000);
    check(b.pc.typed().length === 0 && !b.pc.stuck, 'nothing more is typed');
    shows(b, 'missed', 'and the display says it was missed');
    b.press(KNOB);
    b.pc.find('bios');
    b.run(1000);
    check(b.pc.typed().length > 5, 'one press, and it tries again');
    b.press(KNOB);
    b.pc.typed();
    b.run(2000);
    check(b.pc.typed().length === 0 && !b.pc.stuck, 'another press stops it');
  },

  'the boot menu, and right now'() {
    const b = new Board(elf);
    b.run(300);
    b.pc.find('windows');
    b.turn(6);
    b.press(RIGHT);
    b.pc.find('bios');
    b.run(2000);
    check(only_key(b.pc.typed(), F12), 'the right key: F12, for the boot menu');
    b.press(RIGHT);
    b.pc.typed();
    b.press(LEFT, 1000);
    b.run(500);
    check(only_key(b.pc.typed(), F2), 'the left key held: F2 at once');
  },

  'BIOSes with a mind of their own'() {
    for (const as of ['quiet bios', 'odd bios']) {
      const b = new Board(elf);
      b.run(300);
      b.pc.find('windows');
      b.turn(6);
      b.press(KNOB);
      b.pc.find(as);
      b.run(4000);
      check(b.pc.typed().length > 20, `a ${as} gets its key as well`);
    }
  },

  'the USB power goes when the PC restarts'() {
    let b = new Board(elf);
    b.run(300);
    b.pc.find('windows');
    b.turn(6);
    b.press(KNOB);
    b.run(200);
    b = new Board(elf, b.savedFlash());
    b.run(700);
    check(b.oled.on, 'it comes back');
    b.pc.find('bios');
    b.run(3000);
    check(only_key(b.pc.typed(), F2), 'still knows what to do: F2 for DELL');
    b.press(KNOB);
    b.run(200);

    b = new Board(elf, b.savedFlash());
    b.run(300);
    shows(b, 'menu-06', 'stopped, and switched on again: the menu, with DELL');
    b.press(KNOB);
    b = new Board(elf, b.savedFlash());   // left ready in a drawer, then plugged into a running PC
    b.run(300);
    b.pc.find('windows');
    b.run(10000);
    check(b.pc.typed().length === 0, 'never types into a PC that was already running');
    b.pc.find('bios');
    b.run(2000);
    check(b.pc.typed().length > 10, 'but does when that one restarts');
  },

  'saving, a hundred times'() {
    let b = new Board(elf);
    b.run(200);
    const n = b.writes;
    for (let i = 0; i < 50; i++) b.press(i % 2 ? LEFT : RIGHT);   // ready, stop, ready, stop...
    check(b.writes - n >= 50, `${b.writes - n} records`);
    b.turn(3);
    b.run(3500);
    b = new Board(elf, b.savedFlash());
    b.run(300);
    shows(b, 'menu-03', 'the newest one counts');
    const flash = b.savedFlash();
    flash.fill(0x55);
    b = new Board(elf, flash);
    b.run(300);
    shows(b, 'menu-00', 'junk in the flash does no harm');
    b.turn(1);
    b.run(3500);
    b = new Board(elf, b.savedFlash());
    b.run(300);
    shows(b, 'menu-01', '... and it can save again');
  },

  'presets, and changing them on a PC'() {
    let b = new Board(elf);
    b.run(300);
    b.pc.find('windows');
    b.press(KNOB, 1000);
    shows(b, 'top-0', 'holding the knob opens the menu');
    b.turn(1);
    shows(b, 'top-1', 'presets');
    b.press(KNOB);
    shows(b, 'preset-0', 'the first one');
    check(b.pc.chords().length === 0, 'nothing typed so far');
    b.press(LEFT);
    b.run(200);
    check(JSON.stringify(b.pc.chords()) === '[[1,6]]' && !b.pc.stuck, 'the left key: Ctrl+C, once');
    b.turn(1);
    b.press(RIGHT);
    b.run(200);
    check(JSON.stringify(b.pc.chords()) === '[[8,15]]' && !b.pc.stuck, 'the next one, right key: Win+L');
    b.run(3500);
    b = new Board(elf, b.savedFlash());
    b.run(300);
    shows(b, 'preset-1', 'still there after a power cut');

    b.pc.find('windows');
    b.press(KNOB, 1000);
    b.turn(1);
    b.press(KNOB);
    b.run(600);
    shows(b, 'edit', 'edit');
    b.pc.findDrive();
    check(b.pc.device[10] === 2 && b.pc.config[14] === 8, 'now the PC finds a drive');
    const image = join(tmpdir(), `bios-deck-drive-${process.pid}.img`);
    const m = (tool, ...args) => execFileSync(tool, args, { encoding: 'utf8', env: { ...process.env, MTOOLS_SKIP_CHECK: '0' } });
    const drive = b.pc.readDrive();
    writeFileSync(image, drive);
    execFileSync('fsck.vfat', ['-n', image]);
    check(true, 'with a file system in order');
    check(m('mtype', '-i', image, '::PRESETS.TXT').includes('preset WINDOWS'), 'and PRESETS.TXT on it');
    check(m('mtype', '-i', image, '::INFO.TXT').startsWith('BIOS Deck 1.'), 'INFO.TXT says the version');
    const put = (name, text) => {
      const file = `${image}.txt`, before = b.pc.readDrive();
      writeFileSync(image, before);
      writeFileSync(file, text);
      m('mcopy', '-o', '-i', image, file, `::${name}`);
      b.pc.writeDrive(before, new Uint8Array(readFileSync(image)));
      b.run(1200);
    };
    put('note.txt', 'Windows leaves files of its own');
    shows(b, 'edit', "another file changes nothing");
    put('PRESETS.TXT', 'preset A\nleft Foo\nend\n');
    check(b.oled.picture() !== pictures.edit, "the display says when something's wrong");
    const long = '# a long note, so that the file takes several sectors\n'.repeat(20);
    put('PRESETS.TXT', `${long}preset HELLO\n left "Hi, Bob!" Enter\n right Win+R Wait "cmd"\npc LAB\n bios F1\n boot F10\nend\n`);
    check(b.pc.scsi([0x1b, 0, 0, 0, 2]).ok, 'ejecting it');
    b.run(700);
    b.pc.find('windows');
    b.pc.chords();
    b.press(LEFT);
    b.run(1500);
    const typed = b.pc.chords();
    check(JSON.stringify(typed) === JSON.stringify([[2, 11], [0, 12], [0, 54], [0, 44], [2, 5], [0, 18], [0, 5], [2, 30], [0, 40]]), 'the new preset types "Hi, Bob!" and Enter', JSON.stringify(typed));
    b = new Board(elf, b.savedFlash());
    b.run(300);
    b.pc.find('windows');
    b.press(RIGHT);
    b.run(1500);
    check(b.pc.chords().length === 4, 'kept without power');
    b.press(KNOB, 1000);
    b.turn(-1);
    b.press(KNOB);
    b.turn(-1);
    b.press(LEFT);
    b.pc.find('bios');
    b.run(1500);
    check(only_key(b.pc.typed(), 0x3a), "my own PC, one click left: F1");
    b.press(KNOB);

    b.press(KNOB, 1000);
    b.turn(-1);
    b.press(KNOB);
    b.run(600);
    b.pc.findDrive();
    const before = b.pc.readDrive();
    writeFileSync(image, before);
    writeFileSync(`${image}.txt`, 'x');
    m('mcopy', '-o', '-i', image, `${image}.txt`, '::UPDATE');
    b.pc.writeDrive(before, new Uint8Array(readFileSync(image)));
    check(b.runIntoBootloader(), 'a file called UPDATE: ready for a new .uf2');
  },

  'no display, and new firmware'() {
    let b = new Board(elf, null, { display: 'none' });
    b.run(3000);
    check(b.led.some((l) => l.value > 20), 'without a display the LED blinks');
    b.pc.find('windows');
    b.press(LEFT);
    b.pc.find('bios');
    b.run(1000);
    check(b.pc.typed().length > 5, '... and the keys work all the same');
    b = new Board(elf, null, { down: [LEFT, RIGHT] });
    check(b.runIntoBootloader(), 'plugged in with both keys held: ready for a new .uf2');
  },
};

const started = Date.now();
for (const [name, part] of Object.entries(parts)) {
  if (only && !name.includes(only)) continue;
  console.log(`\n${name}`);
  const began = Date.now();
  try { part(); } catch (e) { check(false, 'it runs to the end', e.stack); }
  if (process.env.TIMES) console.log(`      ${((Date.now() - began) / 1000).toFixed(1)} s`);
}
console.log(failed ? `\n${failed} failed` : `\nAll good (${Math.round((Date.now() - started) / 1000)} s)`);
process.exit(failed ? 1 : 0);
