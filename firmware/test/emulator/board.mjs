// A BIOS Deck Lite in the rp2040js emulator: the real firmware, with a pretend display, knob, keys and
// PC around it.
import { execFileSync } from 'node:child_process';
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { Simulator } from 'rp2040js';

const DISPLAY_A = 12, DISPLAY_B = 13, KNOB_A = 15, KNOB_B = 26, LED = 16;
export const KNOB = 14, LEFT = 27, RIGHT = 28;
const FLASH = 0x10000000;

// The RP2040's own start-up code, which Raspberry Pi publishes
async function bootrom() {
  const file = join(tmpdir(), 'rp2040-bootrom.ts');
  if (!existsSync(file)) {
    const url = 'https://raw.githubusercontent.com/wokwi/rp2040js/main/demo/bootrom.ts';
    writeFileSync(file, execFileSync('curl', ['-sfL', url]));
  }
  return new Uint32Array(readFileSync(file, 'utf8').match(/0x[0-9a-f]{8}/g).map(Number));
}
const ROM = await bootrom();

// ---- the 128x32 OLED: listens to its two wires

class Oled {
  constructor() {
    this.ram = new Uint8Array(1024);
    this.on = false;
    this.contrast = this.col = this.row = 0;
    this.cols = [0, 127];
    this.rows = [0, 7];
    this.low = false;   // pulling SDA low, to say yes
    this.bits = this.byte = 0;
    this.sda = this.scl = true;
    this.message = null;
    this.want = [];
  }
  wires(sda, scl) {
    if (scl && this.scl && sda !== this.sda) {
      if (!sda) { this.message = []; this.bits = this.byte = 0; } else this.message = null;
      this.low = false;
    } else if (scl && !this.scl && this.message) {
      if (this.bits < 8) this.byte = (this.byte << 1 | sda) & 255;
      this.bits++;
    } else if (!scl && this.scl && this.message) {
      if (this.bits === 8) this.low = this.got(this.byte);
      if (this.bits === 9) { this.low = false; this.bits = 0; }
    }
    this.sda = sda;
    this.scl = scl;
  }
  got(v) {
    const n = this.message.length;
    if (n === 0 && v !== 0x78) { this.message = null; return false; }
    this.message.push(v);
    if (n === 1) this.want = [];
    if (n >= 2) (this.message[1] === 0x40 ? this.data(v) : this.command(v));
    return true;
  }
  command(v) {
    this.want.push(v);
    const [c, a, b] = this.want;
    const need = { 0x81: 1, 0xd5: 1, 0xa8: 1, 0xd3: 1, 0x8d: 1, 0x20: 1, 0xda: 1, 0xd9: 1, 0xdb: 1, 0x21: 2, 0x22: 2 }[c] || 0;
    if (this.want.length <= need) return;
    this.want = [];
    if (c === 0xae || c === 0xaf) this.on = c === 0xaf;
    if (c === 0x81) this.contrast = a;
    if (c === 0x21) { this.cols = [a, b]; this.col = a; }
    if (c === 0x22) { this.rows = [a, b]; this.row = a; }
    if (c === 0x20 && a !== 0) throw new Error('only horizontal addressing is pretended here');
  }
  data(v) {
    this.ram[this.row * 128 + this.col] = v;
    if (this.col++ === this.cols[1]) {
      this.col = this.cols[0];
      this.row = this.row === this.rows[1] ? this.rows[0] : this.row + 1;
    }
  }
  picture() {
    if (!this.on) return 'off';
    let out = '';
    for (let y = 0; y < 32; y++) {
      for (let x = 0; x < 128; x++) out += this.ram[(y >> 3) * 128 + x] >> (y & 7) & 1 ? '#' : '.';
      out += '\n';
    }
    return out;
  }
}

// ---- the board

export class Board {
  // display: 'as built' (SDA and SCL swapped at the display, like Lite v1.0), 'straight' or 'none'
  constructor(elf, flash, { display = 'as built', down = [] } = {}) {
    this.sim = new Simulator();
    this.mcu = this.sim.rp2040;
    this.clock = this.sim.clock;
    this.mcu.loadBootrom(ROM);
    this.mcu.logger = { debug() {}, info() {}, warn() {}, error(...a) { console.error(...a); } };
    this.loadElf(elf);
    if (flash) this.mcu.flash.set(flash, 0x1fc000);
    this.mcu.core.PC = FLASH;
    this.pin = (n) => this.mcu.gpio[n];

    for (const n of [KNOB, LEFT, RIGHT, KNOB_A, KNOB_B]) this.pin(n).setInputValue(!down.includes(n));
    this.oled = display === 'none' ? null : new Oled();
    const wire = () => {
      const free = (n) => this.pin(n).value !== 0;   // 0: the chip pulls it low
      let a = free(DISPLAY_A), b = free(DISPLAY_B);
      if (this.oled) {
        const swapped = display === 'as built';
        this.oled.wires(swapped ? b : a, swapped ? a : b);
        if (this.oled.low) swapped ? (b = false) : (a = false);
      }
      this.pin(DISPLAY_A).setInputValue(a);
      this.pin(DISPLAY_B).setInputValue(b);
    };
    this.pin(DISPLAY_A).addListener(wire);
    this.pin(DISPLAY_B).addListener(wire);
    wire();

    // The LED. The emulator would run the PIO when it has time, so it's stepped here: whenever something
    // is sent, until it's out. The length of each pulse says 0 or 1.
    this.led = [];
    const pio = this.mcu.pio[0], [machine] = pio.machines, write = pio.writeUint32.bind(pio);
    let before = 0, up = null, value = 0, bits = 0;
    pio.run = () => {};
    pio.writeUint32 = (offset, v) => {
      write(offset, v);
      if (offset !== 0x10) return;   // TXF0
      bits = value = 0;
      up = null;
      for (let i = 0; i < 120; i++) { before = machine.cycles; pio.step(); }
    };
    this.pin(LED).addListener((v) => {
      if (v === 1) { up = before; return; }
      if (up === null) return;
      const ns = (before - up) * (machine.clockDivInt + machine.clockDivFrac / 256) * 8;
      if (ns < 200 || ns > 1000 || (ns > 450 && ns < 650)) this.ledTrouble = `a pulse of ${ns} ns`;
      value = value << 1 | (ns > 500);
      if (++bits === 24) this.led.push({ ms: this.ms, value });
    });
    this.pc = new Pc(this);
  }

  loadElf(file) {
    const elf = readFileSync(file), u32 = (o) => elf.readUInt32LE(o), u16 = (o) => elf.readUInt16LE(o);
    const segments = [];
    for (let i = 0; i < u16(44); i++) {
      const p = u32(28) + i * u16(42);
      if (u32(p) !== 1 || !u32(p + 16)) continue;
      const s = { offset: u32(p + 4), virtual: u32(p + 8), physical: u32(p + 12), size: u32(p + 16) };
      segments.push(s);
      if (s.physical >= FLASH && s.physical < FLASH + 0x1000000) {
        this.mcu.flash.set(elf.subarray(s.offset, s.offset + s.size), s.physical - FLASH);
      }
    }
    // Erasing and writing flash go through the flash chip's own commands, which the emulator doesn't
    // know. They're replaced by a breakpoint and a return, and done in onBreak.
    const sections = Array.from({ length: u16(48) }, (_, i) => u32(32) + i * u16(46));
    const symtab = sections.find((s) => u32(s + 4) === 2), names = u32(sections[u32(symtab + 24)] + 16);
    const patch = (name, code) => {
      for (let o = u32(symtab + 16); o < u32(symtab + 16) + u32(symtab + 20); o += 16) {
        const at = names + u32(o);
        if (elf.toString('latin1', at, elf.indexOf(0, at)) !== name) continue;
        const address = u32(o + 4) & ~1, s = segments.find((x) => address >= x.virtual && address < x.virtual + x.size);
        this.mcu.flash.set([code, 0xbe, 0x70, 0x47], address - s.virtual + s.physical - FLASH);
        return;
      }
      throw new Error(`no ${name} in the firmware`);
    };
    patch('flash_range_erase', 1);
    patch('flash_range_program', 2);
    this.writes = 0;
    this.mcu.onBreak = (code) => {
      const [a, b, c] = this.mcu.core.registers;
      if (code === 1) {
        if (a % 4096 || b % 4096) throw new Error('erase: not whole sectors');
        this.mcu.flash.fill(255, a, a + b);
        this.clock.tick(45e6);
      } else if (code === 2) {
        if (a % 256 || c % 256) throw new Error('write: not whole pages');
        for (let i = 0; i < c; i++) this.mcu.flash[a + i] &= this.mcu.readUint8(b + i);
        this.writes++;
        this.clock.tick(700e3);
      } else throw new Error(`the firmware stopped at a breakpoint (${code})`);
    };
  }
  get ms() { return this.clock.nanos / 1e6; }
  savedFlash() { return this.mcu.flash.slice(0x1fc000, 0x200000); }

  run(ms) {
    const end = this.clock.nanos + ms * 1e6, { core } = this.mcu, { clock } = this;
    while (clock.nanos < end) {
      const left = end - clock.nanos;
      if (core.waiting) clock.tick(clock.nextAlarm ? Math.min(clock.nanosToNextAlarm, left) || 1 : left);
      else clock.tick(core.executeInstruction() * 8);
    }
  }

  // Runs until the RP2040's own USB start-up code waits for a new .uf2. (No further: the emulator gets
  // stuck there.) Says whether it got that far.
  runIntoBootloader() {
    const { core } = this.mcu;
    for (let i = 0; i < 2e6; i++) {
      if (core.waiting && core.PC < 0x4000) return true;
      if (core.waiting) this.run(0.01);
      else this.clock.tick(core.executeInstruction() * 8);
    }
    return false;
  }

  press(key, ms = 120) {
    for (const v of [0, 1, 0, 1, 0]) { this.pin(key).setInputValue(!!v); this.run(0.4); }   // it bounces
    this.run(ms);
    for (const v of [1, 0, 1]) { this.pin(key).setInputValue(!!v); this.run(0.4); }
    this.run(30);
  }
  turn(clicks, stepMs = 6) {
    const right = [[0, 1], [0, 0], [1, 0], [1, 1]];
    for (let i = 0; i < Math.abs(clicks); i++) {
      let was = [1, 1];
      for (const now of clicks > 0 ? right : [[1, 0], [0, 0], [0, 1], [1, 1]]) {
        for (const [a, b] of [now, was, now]) {   // it bounces
          this.pin(KNOB_A).setInputValue(!!a);
          this.pin(KNOB_B).setInputValue(!!b);
          this.run(0.3);
        }
        this.run(stepMs - 0.9);
        was = now;
      }
    }
    this.run(60);
  }
}

// ---- the PC at the other end of the USB cable

const IN = 0x80, CLASS = 0x21;

class Pc {
  constructor(board) {
    this.board = board;
    this.usb = board.mcu.usbCtrl;
    this.reports = [];
    this.transfer = null;
    this.resets = 0;
    this.usb.onUSBEnabled = () => { this.device_ready = true; };
    this.usb.onResetReceived = () => { this.resets++; };
    this.usb.onEndpointWrite = (ep, data) => {
      if (ep === 1 && this.isDrive) {
        // The chip has two buffers for this. When both are filled at once, the emulator sends the second first
        const { clock } = board, both = this.bulkAt === clock.nanos;
        if (both) this.bulk.splice(this.bulk.length - this.bulkLast, 0, ...data);
        else this.bulk.push(...data);
        this.bulkAt = both ? -1 : clock.nanos;
        this.bulkLast = data.length;
        return;
      }
      if (ep === 1) { this.reports.push({ ms: board.ms, data: [...data] }); return; }
      const t = this.transfer;
      if (!t) return;
      t.got.push(...data);
      if (t.out || data.length < 64 || t.got.length >= t.want) t.last = true;
      if (t.out) t.done = true;
    };
    this.usb.onEndpointRead = (ep) => {
      if (ep === 1) this.listens = true;
      if (ep !== 0) return;
      const t = this.transfer;
      this.usb.endpointReadDone(0, new Uint8Array(t && t.out ? t.out : []));
      if (t && !t.out) t.done = true;
    };
  }
  control(type, request, value, index, length, out) {
    const t = this.transfer = { got: [], want: length, out: type & IN ? null : out || [], done: false };
    this.usb.sendSetupPacket(new Uint8Array([type, request, value & 255, value >> 8, index & 255, index >> 8, length & 255, length >> 8]));
    for (let i = 0; i < 200 && !t.done; i++) this.board.run(0.25);
    if (!t.done) throw new Error(`the Deck doesn't answer request ${request}, value 0x${value.toString(16)}`);
    this.transfer = null;
    this.board.run(0.5);
    return t.got;
  }
  reset() {
    const n = this.resets;
    this.usb.resetDevice();
    for (let i = 0; i < 100 && this.resets === n; i++) this.board.run(1);
    if (this.resets === n) throw new Error("the Deck didn't notice the USB reset");
    this.board.run(2);
  }
  // Finds the Deck like a BIOS ('bios'), a BIOS that never says how it wants its keys ('quiet bios'), one
  // that reads the full descriptor ('odd bios') or Windows ('windows')
  find(as) {
    this.isDrive = false;
    this.reset();
    this.device = this.control(IN, 6, 0x100, 0, as === 'windows' ? 64 : 8);
    if (as !== 'quiet bios') this.reset();
    this.control(0, 5, 7, 0, 0);
    this.device = this.control(IN, 6, 0x100, 0, 18);
    const head = this.control(IN, 6, 0x200, 0, 9);
    this.config = this.control(IN, 6, 0x200, 0, head[2]);
    if (as === 'windows') {
      this.strings = [1, 2, 3].map((i) => {
        const s = this.control(IN, 6, 0x300 | i, 0x409, 255);
        if (s[0] !== s.length) throw new Error('a text descriptor has the wrong length');
        return String.fromCharCode(...s.slice(2).filter((_, k) => k % 2 === 0));
      });
    }
    this.control(0, 9, 1, 0, 0);
    if (as === 'bios') {
      this.board.run(30);
      this.control(CLASS, 11, 0, 0, 0);          // boot protocol, please
      this.control(CLASS, 10, 0, 0, 0);          // only report changes
    } else if (as !== 'quiet bios') {
      this.control(CLASS, 10, 0, 0, 0);
      this.report = this.control(IN | 1, 6, 0x2200, 0, 255);
      this.control(CLASS, 9, 0x200, 0, 1, [1]);  // Num Lock on
    }
  }
  // ---- the Deck as a drive
  findDrive() {
    this.isDrive = true;
    this.listens = false;
    this.bulk = [];
    this.reset();
    this.control(0, 5, 7, 0, 0);
    this.device = this.control(IN, 6, 0x100, 0, 18);
    const head = this.control(IN, 6, 0x200, 0, 9);
    this.config = this.control(IN, 6, 0x200, 0, head[2]);
    this.control(0, 9, 1, 0, 0);
    this.scsi([0]);                                // are you ready?
    const c = this.scsi([0x25], 8).data;           // how big?
    this.sectors = (c[0] << 24 | c[1] << 16 | c[2] << 8 | c[3]) + 1;
  }
  until(ok, what) {
    for (let i = 0; i < 4000 && !ok(); i++) this.board.run(0.05);
    if (!ok()) throw new Error(`the drive doesn't ${what}`);
  }
  send(data) {
    for (let i = 0; i < data.length; i += 64) {
      this.until(() => this.listens, 'listen');
      this.listens = false;
      this.usb.endpointReadDone(1, new Uint8Array(data.slice(i, i + 64)));
    }
  }
  scsi(command, want = 0, out = null) {
    const n = out ? out.length : want, cmd = [...command, ...Array(16).fill(0)].slice(0, 16);
    this.bulk = [];
    this.send([0x55, 0x53, 0x42, 0x43, 1, 2, 3, 4, n & 255, n >> 8 & 255, n >> 16, 0, out ? 0 : 0x80, 0, 10, ...cmd]);
    if (out) this.send(out);
    this.until(() => this.bulk.length >= want + 13, `answer command 0x${command[0].toString(16)}`);
    const end = this.bulk.slice(want);
    if (end[0] !== 0x55 || end[3] !== 0x53) throw new Error(`a strange end: ${end}`);
    return { data: this.bulk.slice(0, want), ok: end[12] === 0 };
  }
  readDrive() {
    const out = [];
    for (let i = 0; i < this.sectors; i += 8) out.push(...this.scsi([0x28, 0, 0, 0, i >> 8, i & 255, 0, 0, 8], 4096).data);
    return Uint8Array.from(out);
  }
  // Writes the sectors that differ
  writeDrive(before, after) {
    for (let i = 0; i < this.sectors; i++) {
      const now = after.slice(i * 512, i * 512 + 512);
      if (now.every((v, k) => v === before[i * 512 + k])) continue;
      if (!this.scsi([0x2a, 0, 0, 0, i >> 8, i & 255, 0, 0, 1], 0, [...now]).ok) throw new Error('the drive refuses a sector');
    }
  }
  // What a preset types: [[modifiers, key]]
  chords() {
    const out = this.reports.filter((r) => r.data[0] || r.data[2]).map((r) => [r.data[0], r.data[2]]);
    const last = this.reports.at(-1);
    this.stuck = last && (last.data[0] || last.data[2]);
    this.reports = [];
    return out;
  }
  // What was typed since the last time: [{key, ms, held}]
  typed() {
    const out = [], reports = this.reports;
    this.reports = [];
    let down = null;
    for (const { ms, data } of reports) {
      if (data.length !== 8 || data[0] || data[1] || data.slice(3).some(Boolean)) throw new Error(`a strange report: ${data}`);
      if (data[2] && down) throw new Error('two presses without letting go');
      if (data[2]) down = { key: data[2], ms };
      else if (down) { out.push({ ...down, held: ms - down.ms }); down = null; }
    }
    this.stuck = down;
    return out;
  }
}
