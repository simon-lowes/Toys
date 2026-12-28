export class StudioVisualizer {
  constructor(canvas, readoutEl) {
    this.canvas = canvas;
    this.ctx = canvas.getContext('2d');
    this.readoutEl = readoutEl;
    this.accent = '#d48c38';
    this.meters = new Float32Array(52);
    this.meters[9] = 1.0; // default correlation
    this.onSlotLevels = null;
    this.rafId = 0;
    this.start();
  }

  setAccent(hex) {
    this.accent = hex || '#d48c38';
  }

  updateMeters(arr) {
    if (arr && arr.length >= 52) {
      this.meters.set(arr);
      if (this.onSlotLevels) this.onSlotLevels(arr.subarray(44, 52));
    }
  }

  start() {
    const draw = () => {
      this.render();
      this.rafId = requestAnimationFrame(draw);
    };
    this.rafId = requestAnimationFrame(draw);
  }

  render() {
    const c = this.ctx;
    const w = this.canvas.width;
    const h = this.canvas.height;
    const m = this.meters;

    c.clearRect(0, 0, w, h);
    c.fillStyle = '#0b0c0e';
    c.fillRect(0, 0, w, h);

    // Subtle horizontal graticule
    c.strokeStyle = 'rgba(255,255,255,0.06)';
    c.lineWidth = 1;
    c.beginPath();
    c.moveTo(46, h / 2);
    c.lineTo(w - 46, h / 2);
    c.stroke();

    // Curve area (32 telemetry points from Wasm vizCurve)
    const x0 = 52;
    const cw = w - 104;
    const padY = 8;
    const ch = h - padY * 2;

    c.beginPath();
    for (let i = 0; i < 32; i++) {
      const v = Math.max(0, Math.min(1, m[12 + i]));
      const x = x0 + (i / 31) * cw;
      const y = h - padY - v * ch;
      if (i === 0) c.moveTo(x, y);
      else c.lineTo(x, y);
    }
    c.strokeStyle = this.accent;
    c.lineWidth = 2.2;
    c.stroke();

    c.lineTo(x0 + cw, h - padY);
    c.lineTo(x0, h - padY);
    c.closePath();
    c.fillStyle = hexToRgba(this.accent, 0.2);
    c.fill();

    // Input & output stereo LED meters
    this.drawBar(10, m[0], '#7fa66d', 'IL');
    this.drawBar(24, m[1], '#7fa66d', 'IR');
    this.drawBar(w - 34, m[2], this.accent, 'OL');
    this.drawBar(w - 20, m[3], this.accent, 'OR');

    // Readout text
    const corr = m[9];
    const gr = m[8];
    const corrTxt = (corr >= 0 ? '+' : '') + corr.toFixed(2);
    if (this.readoutEl) {
      this.readoutEl.textContent = `CORR ${corrTxt} | GR ${gr.toFixed(1)} dB`;
    }
  }

  drawBar(x, level, col, lbl) {
    const c = this.ctx;
    const h = this.canvas.height - 22;
    const lv = Math.max(0, Math.min(1, level));
    c.fillStyle = '#181a1e';
    c.fillRect(x, 6, 10, h);
    c.fillStyle = lv > 0.94 ? '#d94a3a' : col;
    c.fillRect(x, 6 + (h - lv * h), 10, lv * h);
    c.fillStyle = '#8b867d';
    c.font = '9px "JetBrains Mono", monospace';
    c.textAlign = 'center';
    c.fillText(lbl, x + 5, this.canvas.height - 4);
  }
}

function hexToRgba(hex, alpha) {
  const clean = hex.replace('#', '');
  const n = parseInt(clean, 16);
  const r = (n >> 16) & 255;
  const g = (n >> 8) & 255;
  const b = n & 255;
  return `rgba(${r}, ${g}, ${b}, ${alpha})`;
}
