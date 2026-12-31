const ASSET_VER = 'v=1.0.0-b26';
import initToysWasm from './wasm/toys_dsp.js?v=1.0.0-b26';

export const STUDIO_LOOPS = [
  // Isolated — Drums & Percussion (singular)
  { id: 'solo_snare', label: 'Solo Dry Snare & Rimshots', group: 'Isolated — Drums & Percussion', file: './assets/loops/solo_snare.mp3', baseBpm: 120 },
  { id: 'solo_kick', label: 'Solo Dry Kick Drum', group: 'Isolated — Drums & Percussion', file: './assets/loops/solo_kick.mp3', baseBpm: 120 },
  { id: 'solo_hihat', label: 'Solo Crisp Hi-Hats', group: 'Isolated — Drums & Percussion', file: './assets/loops/solo_hihat.mp3', baseBpm: 120 },
  { id: 'solo_clap_wood', label: 'Solo Handclaps & Wood Clave', group: 'Isolated — Drums & Percussion', file: './assets/loops/solo_clap_wood.mp3', baseBpm: 120 },
  { id: 'solo_conga', label: 'Solo Dry Tumbadora Conga', group: 'Isolated — Drums & Percussion', file: './assets/loops/solo_conga.mp3', baseBpm: 120 },
  { id: 'solo_djembe', label: 'Solo Dry Goat-Skin Djembe', group: 'Isolated — Drums & Percussion', file: './assets/loops/solo_djembe.mp3', baseBpm: 120 },
  // Isolated — Tuned Percussion (singular)
  { id: 'solo_marimba', label: 'Solo Dry Rosewood Marimba', group: 'Isolated — Tuned Percussion', file: './assets/loops/solo_marimba.mp3', baseBpm: 120 },
  { id: 'solo_kalimba', label: 'Solo Dry Kalimba Tines', group: 'Isolated — Tuned Percussion', file: './assets/loops/solo_kalimba.mp3', baseBpm: 120 },
  { id: 'solo_vibraphone', label: 'Solo Dry Jazz Vibraphone', group: 'Isolated — Tuned Percussion', file: './assets/loops/solo_vibraphone.mp3', baseBpm: 120 },
  { id: 'solo_handpan', label: 'Solo Dry Steel Handpan', group: 'Isolated — Tuned Percussion', file: './assets/loops/solo_handpan.mp3', baseBpm: 120 },
  // Isolated — Voice, Strings & Keys (singular)
  { id: 'solo_vocal', label: 'Solo Dry A Cappella Voice', group: 'Isolated — Voice, Strings & Keys', file: './assets/loops/solo_vocal.mp3', baseBpm: 120 },
  { id: 'solo_clean_eguitar', label: 'Solo Clean Electric Guitar', group: 'Isolated — Voice, Strings & Keys', file: './assets/loops/solo_clean_eguitar.mp3', baseBpm: 120 },
  { id: 'solo_acoustic_guitar', label: 'Solo Dry Acoustic Guitar', group: 'Isolated — Voice, Strings & Keys', file: './assets/loops/solo_acoustic_guitar.mp3', baseBpm: 120 },
  { id: 'solo_electric_bass', label: 'Solo Fingered Electric Bass', group: 'Isolated — Voice, Strings & Keys', file: './assets/loops/solo_electric_bass.mp3', baseBpm: 120 },
  { id: 'solo_rhodes', label: 'Solo Dry Suitcase Rhodes', group: 'Isolated — Voice, Strings & Keys', file: './assets/loops/solo_rhodes.mp3', baseBpm: 120 },
  { id: 'solo_piano', label: 'Solo Dry Concert Piano', group: 'Isolated — Voice, Strings & Keys', file: './assets/loops/solo_piano.mp3', baseBpm: 120 },
  // Ensemble — Western Drums & Percussion
  { id: 'drums', label: 'Live Studio Drum Kit', group: 'Ensemble — Western Drums & Percussion', file: './assets/loops/drums.mp3', baseBpm: 120 },
  { id: 'funk_break', label: '70s Funk Soul Breakbeat', group: 'Ensemble — Western Drums & Percussion', file: './assets/loops/funk_break.mp3', baseBpm: 120 },
  { id: 'jazz_brushes', label: 'Brushed Jazz Kit', group: 'Ensemble — Western Drums & Percussion', file: './assets/loops/jazz_brushes.mp3', baseBpm: 120 },
  { id: 'latin_conga', label: 'Afro-Cuban Conga & Bongo', group: 'Ensemble — Western Drums & Percussion', file: './assets/loops/latin_conga.mp3', baseBpm: 120 },
  // Ensemble — World Percussion
  { id: 'djembe', label: 'West African Djembe Ensemble', group: 'Ensemble — World Percussion', file: './assets/loops/djembe.mp3', baseBpm: 120 },
  { id: 'samba', label: 'Brazilian Samba Batucada', group: 'Ensemble — World Percussion', file: './assets/loops/samba.mp3', baseBpm: 120 },
  { id: 'darbuka', label: 'Middle Eastern Darbuka & Riq', group: 'Ensemble — World Percussion', file: './assets/loops/darbuka.mp3', baseBpm: 120 },
  { id: 'tabla', label: 'Indian Tabla & Dholak', group: 'Ensemble — World Percussion', file: './assets/loops/tabla.mp3', baseBpm: 120 },
  // Ensemble — Tuned Percussion
  { id: 'marimba', label: 'Rosewood Concert Marimba', group: 'Ensemble — Tuned Percussion', file: './assets/loops/marimba.mp3', baseBpm: 120 },
  { id: 'kalimba', label: 'African Kalimba / Mbira', group: 'Ensemble — Tuned Percussion', file: './assets/loops/kalimba.mp3', baseBpm: 120 },
  { id: 'gamelan', label: 'Balinese Gamelan Metallophones', group: 'Ensemble — Tuned Percussion', file: './assets/loops/gamelan.mp3', baseBpm: 120 },
  { id: 'handpan', label: 'Acoustic Steel Handpan', group: 'Ensemble — Tuned Percussion', file: './assets/loops/handpan.mp3', baseBpm: 120 },
  { id: 'vibraphone', label: 'Jazz Vibraphone Chords', group: 'Ensemble — Tuned Percussion', file: './assets/loops/vibraphone.mp3', baseBpm: 120 },
  // Ensemble — Western & World Music
  { id: 'guitar', label: 'Fingerpicked Acoustic Guitar', group: 'Ensemble — Western & World Music', file: './assets/loops/guitar.mp3', baseBpm: 120 },
  { id: 'flamenco', label: 'Spanish Flamenco Nylon Guitar', group: 'Ensemble — Western & World Music', file: './assets/loops/flamenco.mp3', baseBpm: 120 },
  { id: 'epiano', label: 'Suitcase Rhodes & Upright Bass', group: 'Ensemble — Western & World Music', file: './assets/loops/epiano.mp3', baseBpm: 120 },
  { id: 'upright_bass', label: 'Plucked Upright Double Bass', group: 'Ensemble — Western & World Music', file: './assets/loops/upright_bass.mp3', baseBpm: 120 },
  { id: 'koto', label: 'Japanese Koto & Guzheng Zither', group: 'Ensemble — Western & World Music', file: './assets/loops/koto.mp3', baseBpm: 120 },
  { id: 'acid', label: 'Analog 303 & Sub Bass Groove', group: 'Ensemble — Western & World Music', file: './assets/loops/acid.mp3', baseBpm: 120 },
  { id: 'pad', label: 'Cinematic Chamber Strings & Brass', group: 'Ensemble — Western & World Music', file: './assets/loops/pad.mp3', baseBpm: 120 },
  { id: 'vocal', label: 'Expressive Soul Vocal Phrase', group: 'Ensemble — Western & World Music', file: './assets/loops/vocal.mp3', baseBpm: 120 },
];

const STUDIO_LOOP_MAP = new Map(STUDIO_LOOPS.map((l) => [l.id, l]));

function formatSampleRate(sr) {
  const khz = Number(sr) / 1000;
  return `${Number.isInteger(khz) ? khz : Number(khz.toFixed(1))} kHz`;
}

// Loads studio-grade Western & world audio loops and isolated singular sounds (with procedural fallback),
// manages resilient 3-tier Web Audio engine (AudioWorklet -> Blob Worklet -> ScriptProcessorNode),
// plus live mic, file upload, and offline WAV bounce.
export class ToysAudioEngine {
  constructor() {
    this.ctx = null;
    this.worklet = null;
    this.scriptNode = null;
    this.wasmBytes = null;
    this.mainWasm = null;
    this.sourceNode = null;
    this.inAnalyser = null;
    this.outAnalyser = null;
    this._fftScratchIn = new Uint8Array(1024);
    this._fftScratchOut = new Uint8Array(1024);
    this._waveScratch = new Uint8Array(2048);
    this._binLogEdges = null;
    this.micStream = null;
    this.uploadedBuffer = null;
    this.loopRawBytes = new Map();
    this.loopBuffers = new Map();
    this.loopPromises = new Map();
    this._startSeq = 0;
    this.playing = false;
    this.currentStem = 'drums';
    this.bpm = 120;
    this.modeSingle = false;
    this.singleBypassed = false;
    this.singleBypassGain = 0.0;
    this.rackBypassed = false;
    this.rackBypassGain = 0.0;
    this.midiNote = -1;
    this.scriptPtrL = 0;
    this.scriptPtrR = 0;
    this.scriptMeterPtr = 0;
    this.scriptMeterTick = 0;
    this.engineTier = 'none';
    this.hasFatalError = false;
    this.audioUnlocked = false;
    this.metadataPromise = null;
    this.startPromise = null;
    this.onEngineReady = null;
    this.onMeters = null;
    this.onRackState = null;
    this.onStatus = null;
    this.onError = null;
    this.onImportResult = null;
  }

  ensureAnalysers() {
    if (!this.ctx) return;
    if (!this.inAnalyser) {
      const a = this.ctx.createAnalyser();
      a.fftSize = 2048;
      a.smoothingTimeConstant = 0.76;
      a.minDecibels = -90;
      a.maxDecibels = -8;
      this.inAnalyser = a;
    }
    if (!this.outAnalyser) {
      const a = this.ctx.createAnalyser();
      a.fftSize = 2048;
      a.smoothingTimeConstant = 0.76;
      a.minDecibels = -90;
      a.maxDecibels = -8;
      this.outAnalyser = a;
    }
    if (!this._binLogEdges) {
      const nyq = (this.ctx.sampleRate || 48000) * 0.5;
      const nBins = this.outAnalyser.frequencyBinCount; // 1024
      const edges = new Uint16Array(65);
      for (let i = 0; i <= 64; i += 1) {
        const f = 20 * Math.pow(Math.min(20000, nyq) / 20, i / 64);
        edges[i] = Math.max(0, Math.min(nBins - 1, Math.round((f / nyq) * nBins)));
      }
      this._binLogEdges = edges;
    }
  }

  /**
   * Samples live pre/post-FX 64-bin log spectrum and 256-sample waveform into caller buffers.
   * Zero allocations per call; uses rising zero-crossing trigger for a steady CRT scope trace.
   */
  sampleAudioVisuals(outBins64, inBins64, wave256) {
    const active = Boolean(this.playing && this.ctx && this.ctx.state === 'running' && this.outAnalyser);
    if (!active) {
      outBins64.fill(0);
      inBins64.fill(0);
      wave256.fill(128);
      return { active: false, energy: 0 };
    }
    this.ensureAnalysers();
    this.outAnalyser.getByteFrequencyData(this._fftScratchOut);
    this.inAnalyser.getByteFrequencyData(this._fftScratchIn);
    this.outAnalyser.getByteTimeDomainData(this._waveScratch);

    const edges = this._binLogEdges;
    let sum = 0;
    for (let i = 0; i < 64; i += 1) {
      const b0 = edges[i];
      const b1 = Math.max(b0 + 1, edges[i + 1]);
      let maxOut = 0;
      let maxIn = 0;
      for (let k = b0; k < b1; k += 1) {
        if (this._fftScratchOut[k] > maxOut) maxOut = this._fftScratchOut[k];
        if (this._fftScratchIn[k] > maxIn) maxIn = this._fftScratchIn[k];
      }
      outBins64[i] = maxOut;
      inBins64[i] = maxIn;
      sum += maxOut;
    }

    // Rising-edge zero-crossing trigger inside [4..1020] stabilizes oscilloscope trace horizontally
    const srcW = this._waveScratch;
    let trigIdx = 0;
    for (let i = 4; i <= 1020; i += 1) {
      if (srcW[i - 1] < 128 && srcW[i] >= 128 && srcW[i + 3] - srcW[i - 3] >= 3) {
        trigIdx = i;
        break;
      }
    }
    for (let i = 0; i < 256; i += 1) {
      wave256[i] = srcW[trigIdx + i * 4];
    }
    return { active: true, energy: Math.min(1, sum / (64 * 165)) };
  }

  async prefetchLoopBytes(stem) {
    const entry = STUDIO_LOOP_MAP.get(stem);
    if (!entry || this.loopRawBytes.has(stem)) return this.loopRawBytes.get(stem) || null;
    try {
      const resp = await fetch(`${entry.file}?${ASSET_VER}`);
      if (!resp.ok) return null;
      const bytes = await resp.arrayBuffer();
      this.loopRawBytes.set(stem, bytes);
      return bytes;
    } catch {
      return null;
    }
  }

  async loadLoopBuffer(stem) {
    const entry = STUDIO_LOOP_MAP.get(stem);
    if (!entry || !this.ctx) return null;
    if (this.loopBuffers.has(stem)) return this.loopBuffers.get(stem);
    if (this.loopPromises.has(stem)) return this.loopPromises.get(stem);

    const p = (async () => {
      try {
        const raw = this.loopRawBytes.get(stem) || (await this.prefetchLoopBytes(stem));
        if (!raw || raw.byteLength < 1024) return null;
        const decoded = await this.ctx.decodeAudioData(raw.slice(0));
        this.loopBuffers.set(stem, decoded);
        return decoded;
      } catch {
        return null;
      } finally {
        this.loopPromises.delete(stem);
      }
    })();
    this.loopPromises.set(stem, p);
    return p;
  }

  async loadMetadata() {
    if (this.metadataPromise) return this.metadataPromise;
    this.metadataPromise = (async () => {
      const resp = await fetch(`./src/wasm/toys_dsp.wasm?${ASSET_VER}`);
      if (!resp.ok) throw new Error(`Failed to fetch toys_dsp.wasm (${resp.status})`);
      this.wasmBytes = await resp.arrayBuffer();
      // Non-blocking prefetch of default studio loop so first Start Audio feels instant
      this.prefetchLoopBytes('drums');
      // Main-thread instance used for catalog metadata, offline WAV bounce, and ScriptProcessor fallback
      this.mainWasm = await initToysWasm({ wasmBinary: this.wasmBytes.slice(0) });
      this.mainWasm._toys_init(48000, 512);
      const catalog = JSON.parse(this.mainWasm.UTF8ToString(this.mainWasm._toys_get_catalog_json()));
      const rackPresets = JSON.parse(this.mainWasm.UTF8ToString(this.mainWasm._toys_get_rack_presets_json()));
      const initialRackState = JSON.parse(this.mainWasm.UTF8ToString(this.mainWasm._toys_rack_get_state_json()));
      return { catalog, rackPresets, initialRackState };
    })();
    try {
      return await this.metadataPromise;
    } catch (err) {
      this.metadataPromise = null;
      throw err;
    }
  }

  wireWorkletNode() {
    return new Promise((resolve, reject) => {
      let settled = false;
      let timer = null;

      const cleanupTimer = () => {
        if (timer !== null) {
          clearTimeout(timer);
          timer = null;
        }
      };

      const fail = (errMsg) => {
        if (settled) return;
        settled = true;
        cleanupTimer();
        this.hasFatalError = true;
        if (this.worklet) {
          try { this.worklet.disconnect(); } catch {}
          this.worklet.port.onmessage = null;
          this.worklet = null;
        }
        this.onStatus?.(`Wasm error: ${errMsg}`, true);
        this.onError?.(errMsg instanceof Error ? errMsg : new Error(String(errMsg)));
        reject(new Error(errMsg));
      };

      const node = new AudioWorkletNode(this.ctx, 'toys-worklet-processor', {
        numberOfInputs: 1,
        numberOfOutputs: 1,
        outputChannelCount: [2],
        processorOptions: {
          // AudioWorkletGlobalScope cannot call fetch(), so pass pre-fetched bytes!
          wasmBytes: this.wasmBytes.slice(0)
        }
      });
      this.worklet = node;

      // ToyBoxRackProcessor::prepare() pre-allocates 8 x 22 DSP slots (~305 MB Wasm heap, ~2-2.5 s in AudioWorklet);
      // explicit errors still reject immediately via fail(), so this timeout only guards a silent hang.
      timer = setTimeout(() => {
        fail('AudioWorklet initialization timed out (10000 ms)');
      }, 10000);

      node.port.onmessage = (e) => {
        const msg = e.data;
        if (!msg) return;
        if (msg.type === 'meters' && this.onMeters) this.onMeters(msg.data);
        else if (msg.type === 'rackState' && this.onRackState) this.onRackState(JSON.parse(msg.json));
        else if (msg.type === 'importResult' && this.onImportResult) this.onImportResult(Boolean(msg.ok));
        else if (msg.type === 'error') {
          if (!settled) {
            fail(msg.error);
          } else {
            this.hasFatalError = true;
            this.onStatus?.(`Wasm error: ${msg.error}`, true);
            this.onError?.(msg.error instanceof Error ? msg.error : new Error(String(msg.error)));
          }
        } else if (msg.type === 'ready') {
          if (settled) return;
          settled = true;
          cleanupTimer();
          this.hasFatalError = false;
          this.onStatus?.(`Wasm DSP active @ ${formatSampleRate(this.ctx.sampleRate)} (${this.engineTier})`);
          resolve();
        }
      };

      node.onprocessorerror = (err) => {
        const detail = err?.message || 'AudioWorklet processor error';
        if (!settled) fail(detail);
        else {
          this.hasFatalError = true;
          this.onStatus?.(`Wasm error: ${detail}`, true);
          this.onError?.(err instanceof Error ? err : new Error(String(detail)));
        }
      };

      this.ensureAnalysers();
      if (this.outAnalyser) node.connect(this.outAnalyser);
      node.connect(this.ctx.destination);
    });
  }

  setupScriptProcessorFallback() {
    const w = this.mainWasm;
    if (!w) {
      this.hasFatalError = true;
      const errMsg = 'Main-thread Wasm engine unavailable';
      this.onStatus?.(`Wasm error: ${errMsg}`, true);
      this.onError?.(new Error(errMsg));
      throw new Error(errMsg);
    }
    w._toys_init(this.ctx.sampleRate, 512);
    this.scriptPtrL = w._malloc(512 * 4);
    this.scriptPtrR = w._malloc(512 * 4);
    this.scriptMeterPtr = w._malloc(52 * 4);

    const bypassSlew = 1.0 - Math.exp(-1.0 / (0.005 * (this.ctx.sampleRate || 48000)));
    const dryL = new Float32Array(512);
    const dryR = new Float32Array(512);
    let bypOutPeakL = 0.0;
    let bypOutPeakR = 0.0;
    let bypOutRmsL = 0.0;
    let bypOutRmsR = 0.0;

    const node = this.ctx.createScriptProcessor(512, 2, 2);
    node.onaudioprocess = (ev) => {
      const inL = ev.inputBuffer.getChannelData(0);
      const inR = ev.inputBuffer.numberOfChannels > 1 ? ev.inputBuffer.getChannelData(1) : inL;
      const outL = ev.outputBuffer.getChannelData(0);
      const outR = ev.outputBuffer.getChannelData(1);
      const n = outL.length;

      dryL.set(inL.subarray(0, n), 0);
      dryR.set(inR.subarray(0, n), 0);

      let heap = w.HEAPF32;
      const idxL = this.scriptPtrL >> 2;
      const idxR = this.scriptPtrR >> 2;
      heap.set(inL.subarray(0, n), idxL);
      heap.set(inR.subarray(0, n), idxR);

      if (this.modeSingle) {
        w._toys_single_process(this.scriptPtrL, this.scriptPtrR, n, this.bpm, this.midiNote);
      } else {
        w._toys_rack_process(this.scriptPtrL, this.scriptPtrR, n, this.bpm, this.midiNote);
      }

      heap = w.HEAPF32;
      outL.set(heap.subarray(idxL, idxL + n));
      outR.set(heap.subarray(idxR, idxR + n));

      const targetByp = (this.modeSingle ? this.singleBypassed : this.rackBypassed) ? 1.0 : 0.0;
      let g = this.modeSingle ? this.singleBypassGain : this.rackBypassGain;
      if (g !== targetByp || g > 1e-5) {
        let pkL = 0.0;
        let pkR = 0.0;
        let sumSqL = 0.0;
        let sumSqR = 0.0;
        for (let i = 0; i < n; i += 1) {
          g += (targetByp - g) * bypassSlew;
          const wet = 1.0 - g;
          const sL = outL[i] * wet + dryL[i] * g;
          const sR = outR[i] * wet + dryR[i] * g;
          outL[i] = sL;
          outR[i] = sR;
          const aL = Math.abs(sL);
          const aR = Math.abs(sR);
          if (aL > pkL) pkL = aL;
          if (aR > pkR) pkR = aR;
          sumSqL += sL * sL;
          sumSqR += sR * sR;
        }
        if (Math.abs(targetByp - g) < 1e-4) g = targetByp;
        if (this.modeSingle) this.singleBypassGain = g;
        else this.rackBypassGain = g;
        if (pkL > bypOutPeakL) bypOutPeakL = pkL;
        if (pkR > bypOutPeakR) bypOutPeakR = pkR;
        bypOutRmsL = Math.sqrt(sumSqL / Math.max(1, n));
        bypOutRmsR = Math.sqrt(sumSqR / Math.max(1, n));
      } else {
        bypOutPeakL = 0.0;
        bypOutPeakR = 0.0;
      }

      if (++this.scriptMeterTick >= 3) {
        this.scriptMeterTick = 0;
        w._toys_get_meters(this.modeSingle ? 1 : 0, this.scriptMeterPtr);
        heap = w.HEAPF32;
        const mIdx = this.scriptMeterPtr >> 2;
        const meters = heap.slice(mIdx, mIdx + 52);
        const effG = this.modeSingle ? this.singleBypassGain : this.rackBypassGain;
        if (effG > 0.001) {
          const wetScale = Math.max(0.0, 1.0 - effG);
          meters[2] = bypOutPeakL;
          meters[3] = bypOutPeakR;
          meters[6] = bypOutRmsL;
          meters[7] = bypOutRmsR;
          meters[8] *= wetScale;
          meters[10] *= wetScale;
          if (!this.modeSingle) {
            for (let s = 12; s < 20; s += 1) meters[s] *= wetScale;
          }
        }
        bypOutPeakL = 0.0;
        bypOutPeakR = 0.0;
        if (this.onMeters) this.onMeters(meters);
      }
    };
    this.ensureAnalysers();
    if (this.outAnalyser) node.connect(this.outAnalyser);
    node.connect(this.ctx.destination);
    this.scriptNode = node;
    this.engineTier = 'ScriptProcessor fallback';
    this.hasFatalError = false;
    this.onStatus?.(`Wasm DSP active @ ${formatSampleRate(this.ctx.sampleRate)} (${this.engineTier})`);
  }

  getActiveNode() {
    return this.worklet || this.scriptNode;
  }

  async ensureStarted() {
    const AudioCtx = window.AudioContext || window.webkitAudioContext;
    if (!this.ctx) {
      try {
        this.ctx = new AudioCtx({ sampleRate: 48000 });
      } catch {
        this.ctx = new AudioCtx();
      }
    }
    const unlockPromise =
      this.ctx.state === 'suspended' || this.ctx.state === 'interrupted'
        ? this.ctx.resume().catch(() => {})
        : Promise.resolve();

    if (this.startPromise) {
      await this.startPromise;
      await unlockPromise;
      this.audioUnlocked = this.ctx.state === 'running';
      return;
    }
    if (this.getActiveNode()) {
      await unlockPromise;
      this.audioUnlocked = this.ctx.state === 'running';
      return;
    }
    this.startPromise = (async () => {
      await unlockPromise;
      if (!this.wasmBytes) {
        await this.loadMetadata();
      }

      // Tier 1: Direct AudioWorklet module
      if (this.ctx.audioWorklet) {
        let moduleLoaded = false;
        try {
          await this.ctx.audioWorklet.addModule(`./src/worklet-processor.js?${ASSET_VER}`);
          moduleLoaded = true;
          this.engineTier = 'AudioWorklet';
          await this.wireWorkletNode();
        } catch (err1) {
          if (moduleLoaded) {
            console.warn('AudioWorklet handshake failed, falling back to ScriptProcessorNode Wasm engine:', err1);
            this.setupScriptProcessorFallback();
          } else {
            // Tier 2: Inline Blob AudioWorklet (works around restricted webview worklet fetch policies)
            try {
              const [wasmJsResp, workletResp] = await Promise.all([
                fetch(`./src/wasm/toys_dsp.js?${ASSET_VER}`),
                fetch(`./src/worklet-processor.js?${ASSET_VER}`)
              ]);
              if (!wasmJsResp.ok || !workletResp.ok) throw new Error('Could not fetch worklet assets');
              let wasmJs = await wasmJsResp.text();
              wasmJs = wasmJs.replace(/export\s+default\s+Module\s*;?/g, 'const initToysWasm = Module;');
              wasmJs = wasmJs.replace(/import\.meta\.url/g, '""');
              let workletJs = await workletResp.text();
              workletJs = workletJs.replace(/import\s+initToysWasm\s+from\s+['"]\.\/wasm\/toys_dsp\.js(?:\?[^'"]*)?['"];?/g, '');
              const blob = new Blob([`${wasmJs}\n${workletJs}`], { type: 'text/javascript' });
              const blobUrl = URL.createObjectURL(blob);
              try {
                await this.ctx.audioWorklet.addModule(blobUrl);
                this.engineTier = 'Blob AudioWorklet';
                await this.wireWorkletNode();
              } finally {
                URL.revokeObjectURL(blobUrl);
              }
            } catch (err2) {
              // Tier 3: Main-thread ScriptProcessorNode backed directly by Wasm module
              console.warn('AudioWorklet unavailable, falling back to ScriptProcessorNode Wasm engine:', err1, err2);
              this.setupScriptProcessorFallback();
            }
          }
        }
      } else {
        this.setupScriptProcessorFallback();
      }

      if (this.ctx.state === 'suspended' || this.ctx.state === 'interrupted') {
        await this.ctx.resume().catch(() => {});
      }
      this.audioUnlocked = this.ctx.state === 'running';
      this.hasFatalError = false;
      this.onEngineReady?.();
    })();
    try {
      await this.startPromise;
    } finally {
      this.startPromise = null;
    }
  }

  writeUtf8Main(str) {
    const w = this.mainWasm;
    const len = w.lengthBytesUTF8(str) + 1;
    const ptr = w._malloc(len);
    w.stringToUTF8(str, ptr, len);
    return ptr;
  }

  postMainRackState() {
    if (!this.mainWasm || !this.onRackState) return;
    const json = this.mainWasm.UTF8ToString(this.mainWasm._toys_rack_get_state_json());
    this.onRackState(JSON.parse(json));
  }

  applyMainMessage(msg) {
    const w = this.mainWasm;
    if (!msg || !w) return;
    switch (msg.type) {
      case 'mode': this.modeSingle = Boolean(msg.single); break;
      case 'bpm': this.bpm = Math.max(40, Math.min(240, Number(msg.bpm) || 120)); break;
      case 'midi': this.midiNote = Number.isFinite(msg.note) ? msg.note : -1; break;
      case 'reset': w._toys_reset(); break;
      case 'rackGlobal': w._toys_rack_set_global(msg.idx, msg.val); break;
      case 'rackLoadPreset': w._toys_rack_load_preset(msg.presetIdx); this.postMainRackState(); break;
      case 'rackAddSlot': w._toys_rack_add_slot(msg.toyId); this.postMainRackState(); break;
      case 'rackRemoveSlot': w._toys_rack_remove_slot(msg.slotIdx); this.postMainRackState(); break;
      case 'rackClear': w._toys_rack_clear_slots(); this.postMainRackState(); break;
      case 'rackMoveSlot': w._toys_rack_move_slot(msg.fromIdx, msg.toIdx); this.postMainRackState(); break;
      case 'rackSlotBypass': w._toys_rack_set_slot_bypass(msg.slotIdx, msg.bypassed ? 1 : 0); break;
      case 'rackSlotSolo': w._toys_rack_set_slot_solo(msg.slotIdx, msg.solo ? 1 : 0); break;
      case 'rackSlotMix': w._toys_rack_set_slot_mix(msg.slotIdx, msg.mix); break;
      case 'rackSlotParam': w._toys_rack_set_slot_param(msg.slotIdx, msg.paramIdx, msg.val); break;
      case 'rackGetState': this.postMainRackState(); break;
      case 'rackSetState': {
        const ptr = this.writeUtf8Main(msg.json || '');
        const ok = w._toys_rack_set_state_json(ptr);
        w._free(ptr);
        if (!msg.silent || !ok) {
          this.postMainRackState();
          if (this.onImportResult) this.onImportResult(Boolean(ok));
        }
        break;
      }
      case 'singleSelect': w._toys_single_select(msg.toyId); break;
      case 'singleParam': w._toys_single_set_param(msg.paramIdx, msg.val); break;
      case 'singleLoadPreset': w._toys_single_load_preset(msg.presetIdx); break;
      case 'singleBypass': this.singleBypassed = Boolean(msg.bypassed); break;
      case 'rackBypass': this.rackBypassed = Boolean(msg.bypassed); break;
      default: break;
    }
  }

  send(msg) {
    if (msg?.type === 'bpm') {
      this.bpm = Math.max(40, Math.min(240, Number(msg.bpm) || 120));
    } else if (msg?.type === 'mode') {
      this.modeSingle = Boolean(msg.single);
    } else if (msg?.type === 'midi') {
      this.midiNote = Number.isFinite(msg.note) ? msg.note : -1;
    } else if (msg?.type === 'singleBypass') {
      this.singleBypassed = Boolean(msg.bypassed);
    } else if (msg?.type === 'rackBypass') {
      this.rackBypassed = Boolean(msg.bypassed);
    }
    if (this.worklet) {
      this.worklet.port.postMessage(msg);
    } else if (this.mainWasm) {
      this.applyMainMessage(msg);
    }
  }

  async start(stem) {
    this.currentStem = stem || this.currentStem;
    const seq = ++this._startSeq;
    await this.ensureStarted();
    if (seq !== this._startSeq) return;
    this.stopSourceOnly();

    const dest = this.getActiveNode();
    this.ensureAnalysers();
    if (this.currentStem === 'mic') {
      try {
        const stream = await navigator.mediaDevices.getUserMedia({ audio: true });
        if (seq !== this._startSeq) {
          for (const tr of stream.getTracks()) tr.stop();
          return;
        }
        this.micStream = stream;
        this.sourceNode = this.ctx.createMediaStreamSource(this.micStream);
        this.sourceNode.connect(dest);
        if (this.inAnalyser) this.sourceNode.connect(this.inAnalyser);
        this.playing = true;
        if (!this.hasFatalError) {
          this.onStatus?.(`Live mic streaming (${this.engineTier})`);
        }
        return;
      } catch (err) {
        this.onStatus?.(`Mic unavailable (${err.message}); falling back to Live Studio Drum Kit`, true);
        this.currentStem = 'drums';
      }
    }

    const loopEntry = STUDIO_LOOP_MAP.get(this.currentStem);
    let buf = null;
    let usedRealLoop = false;
    if (this.currentStem === 'file' && this.uploadedBuffer) {
      buf = this.uploadedBuffer;
    } else if (loopEntry) {
      if (!this.loopBuffers.has(this.currentStem) && !this.hasFatalError) {
        this.onStatus?.(`Loading ${loopEntry.label}…`);
      }
      buf = await this.loadLoopBuffer(this.currentStem);
      if (seq !== this._startSeq) return;
      usedRealLoop = Boolean(buf);
    }
    if (!buf) {
      buf = this.renderStemBuffer(this.currentStem, this.ctx.sampleRate, this.bpm);
    }

    const src = this.ctx.createBufferSource();
    src.buffer = buf;
    src.loop = true;
    if (usedRealLoop && loopEntry?.baseBpm) {
      src.playbackRate.value = Math.max(0.25, Math.min(2.5, this.bpm / loopEntry.baseBpm));
    }
    src.connect(dest);
    if (this.inAnalyser) src.connect(this.inAnalyser);
    src.start();
    this.sourceNode = src;
    this.playing = true;
    if (!this.hasFatalError) {
      const desc = loopEntry ? `${this.currentStem} (${loopEntry.label})` : this.currentStem;
      this.onStatus?.(`Playing ${desc} @ ${this.bpm} BPM (${this.engineTier})`);
    }
  }

  stopSourceOnly() {
    if (this.sourceNode) {
      try { this.sourceNode.stop?.(); } catch {}
      try { this.sourceNode.disconnect(); } catch {}
      this.sourceNode = null;
    }
    if (this.micStream) {
      for (const tr of this.micStream.getTracks()) tr.stop();
      this.micStream = null;
    }
  }

  stop() {
    this._startSeq += 1;
    this.stopSourceOnly();
    this.playing = false;
    this.hasFatalError = false;
    this.onStatus?.('Audio paused');
  }

  async loadAudioFile(file) {
    await this.ensureStarted();
    const arr = await file.arrayBuffer();
    this.uploadedBuffer = await this.ctx.decodeAudioData(arr);
    this.currentStem = 'file';
    this.onStatus?.(`Loaded "${file.name}" (${this.uploadedBuffer.duration.toFixed(1)}s)`);
    if (this.playing) await this.start('file');
  }

  setBpm(bpm) {
    this.bpm = Math.max(40, Math.min(240, Number(bpm) || 120));
    this.send({ type: 'bpm', bpm: this.bpm });
    if (this.playing && this.currentStem !== 'mic' && this.currentStem !== 'file') {
      const loopEntry = STUDIO_LOOP_MAP.get(this.currentStem);
      if (this.sourceNode && this.loopBuffers.has(this.currentStem) && this.ctx && loopEntry?.baseBpm) {
        const rate = Math.max(0.25, Math.min(2.5, this.bpm / loopEntry.baseBpm));
        this.sourceNode.playbackRate.setTargetAtTime(rate, this.ctx.currentTime, 0.015);
        if (!this.hasFatalError) {
          this.onStatus?.(`Playing ${this.currentStem} (${loopEntry.label}) @ ${this.bpm} BPM (${this.engineTier})`);
        }
      } else {
        this.start(this.currentStem);
      }
    }
  }

  // Synthesizes 2-bar musical studio stems directly into AudioBuffer
  renderStemBuffer(stem, sr, bpm) {
    const beats = 8;
    const dur = (beats * 60) / Math.max(40, bpm);
    const len = Math.floor(sr * dur);
    const ctx = this.ctx || { createBuffer: (c, l, r) => new AudioBuffer({ numberOfChannels: c, length: l, sampleRate: r }) };
    const buf = ctx.createBuffer(2, len, sr);
    const L = buf.getChannelData(0);
    const R = buf.getChannelData(1);

    const beatSec = 60 / bpm;
    let rng = 0x51a7beef;
    const noise = () => {
      rng ^= rng << 13; rng ^= rng >>> 17; rng ^= rng << 5;
      return ((rng >>> 0) / 4294967296) * 2 - 1;
    };

    if (stem === 'solo_snare' || stem === 'solo_clap_wood') {
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const step16 = Math.floor((t / beatSec) * 4) % 16;
        const local = ((t / beatSec) * 4) % 1 * (beatSec / 4);
        let s = 0;
        if ([4, 12, 15].includes(step16)) {
          const vel = step16 === 15 ? 0.42 : 0.92;
          const body = stem === 'solo_snare' ? Math.sin(2 * Math.PI * 195 * local) * 0.36 : 0;
          const crack = stem === 'solo_snare' ? noise() * 0.72 : noise() * 0.85 * Math.sin(2 * Math.PI * 1150 * local);
          s = (crack + body) * Math.exp(-local * (stem === 'solo_snare' ? 18 : 28)) * vel;
        }
        L[i] = R[i] = Math.tanh(s * 1.1) * 0.78;
      }
    } else if (stem === 'solo_kick') {
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const step16 = Math.floor((t / beatSec) * 4) % 16;
        const local = ((t / beatSec) * 4) % 1 * (beatSec / 4);
        let s = 0;
        if ([0, 4, 8, 12].includes(step16)) {
          const pitch = 140 * Math.exp(-local * 28) + 48;
          s = Math.sin(2 * Math.PI * pitch * local) * Math.exp(-local * 10.5) * 0.85;
        }
        L[i] = R[i] = Math.tanh(s * 1.15) * 0.82;
      }
    } else if (stem === 'solo_hihat') {
      let prev = 0;
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const step16 = Math.floor((t / beatSec) * 4) % 16;
        const local = ((t / beatSec) * 4) % 1 * (beatSec / 4);
        const raw = noise();
        const hp = raw - prev * 0.92;
        prev = raw;
        const env = (step16 % 4 === 2 ? 22 : 54);
        L[i] = R[i] = hp * Math.exp(-local * env) * (step16 % 2 === 0 ? 0.36 : 0.2);
      }
    } else if (stem === 'solo_electric_bass' || stem === 'upright_bass') {
      const notes = [55, 55, 65.41, 73.42, 82.41, 73.42, 65.41, 49.0];
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const idx = Math.floor((t / beatSec) * 2) % notes.length;
        const lt = ((t / beatSec) * 2) % 1 * (beatSec / 2);
        const f = notes[idx];
        const env = (1 - Math.exp(-lt * 120)) * Math.exp(-lt * 4.5);
        const s = (Math.sin(2 * Math.PI * f * t) * 0.72 + Math.sin(4 * Math.PI * f * t) * 0.22 * Math.exp(-lt * 8)) * env;
        L[i] = R[i] = Math.tanh(s * 1.4) * 0.68;
      }
    } else if (stem === 'drums') {
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const b = t / beatSec;
        const step16 = Math.floor(b * 4) % 16;
        const local = ((b * 4) % 1) * (beatSec / 4);
        let s = 0;
        if ([0, 5, 8, 10].includes(step16)) {
          const pitch = 135 * Math.exp(-local * 26) + 46;
          s += Math.sin(2 * Math.PI * pitch * local) * Math.exp(-local * 11) * 0.72;
        }
        if ([4, 12].includes(step16)) {
          s += (noise() * 0.65 + Math.sin(2 * Math.PI * 190 * local) * 0.35) * Math.exp(-local * 16) * 0.52;
        }
        const hatEnv = (step16 % 2 === 0) ? 38 : 65;
        s += noise() * Math.exp(-local * hatEnv) * (step16 % 2 === 0 ? 0.16 : 0.08);
        L[i] = R[i] = Math.tanh(s * 1.15) * 0.75;
      }
    } else if (stem === 'vocal' || stem === 'solo_vocal') {
      const notes = [220, 261.63, 293.66, 329.63, 293.66, 261.63, 246.94, 220];
      const vowels = [[730, 1090], [530, 1840], [300, 870], [570, 840]];
      let ph = 0;
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const idx = Math.floor(t / beatSec) % notes.length;
        const lt = (t % beatSec) / beatSec;
        const vib = 1 + 0.014 * Math.sin(2 * Math.PI * 5.2 * t) * lt;
        const f0 = notes[idx] * vib;
        ph += f0 / sr;
        if (ph >= 1) ph -= 1;
        const glot = Math.sin(2 * Math.PI * ph) * 0.45 + Math.sin(4 * Math.PI * ph) * 0.25 + Math.sin(6 * Math.PI * ph) * 0.15;
        const [f1, f2] = vowels[idx % vowels.length];
        const form = Math.sin(2 * Math.PI * f1 * t) * 0.18 + Math.sin(2 * Math.PI * f2 * t) * 0.1;
        const env = Math.sin(Math.PI * Math.min(1, lt / 0.85)) * (lt < 0.85 ? 1 : 0.0);
        const y = (glot + form * glot) * env * 0.65;
        L[i] = R[i] = y;
      }
    } else if (stem === 'epiano' || stem === 'solo_rhodes' || stem === 'solo_piano' || stem === 'solo_vibraphone') {
      const chords = [
        [261.63, 329.63, 392.00, 493.88],
        [220.00, 261.63, 329.63, 392.00],
        [174.61, 220.00, 261.63, 329.63],
        [196.00, 246.94, 293.66, 349.23]
      ];
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const bar = Math.floor(t / (beatSec * 2)) % chords.length;
        const lt = t % (beatSec * 2);
        const env = (1 - Math.exp(-lt * 60)) * Math.exp(-lt * 1.45);
        let sum = 0;
        for (const f of chords[bar]) {
          sum += Math.sin(2 * Math.PI * f * t) + 0.18 * Math.sin(2 * Math.PI * f * 2 * t) * Math.exp(-lt * 5);
        }
        const pan = 0.5 + 0.15 * Math.sin(2 * Math.PI * 1.2 * t);
        const sig = Math.tanh(sum * env * 0.35) * 0.65;
        L[i] = sig * (1 - pan * 0.3);
        R[i] = sig * (0.7 + pan * 0.3);
      }
    } else if (stem === 'acid') {
      const seq = [55, 55, 110, 55, 65.4, 55, 82.4, 73.4, 55, 55, 110, 130.8, 82.4, 73.4, 65.4, 49];
      let ph = 0, lp = 0;
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const s16 = Math.floor((t / beatSec) * 4) % 16;
        const lt = ((t / beatSec) * 4) % 1;
        const f = seq[s16];
        ph += f / sr;
        if (ph >= 1) ph -= 1;
        const saw = ph * 2 - 1;
        const cutoff = 0.08 + 0.55 * Math.exp(-lt * 5.2);
        lp += cutoff * (saw - lp);
        const env = Math.exp(-lt * 2.2);
        L[i] = R[i] = Math.tanh(lp * 2.1) * env * 0.58;
      }
    } else if (stem === 'guitar' || stem.startsWith('solo_')) {
      const arp = [329.63, 493.88, 659.25, 493.88, 392.00, 587.33, 783.99, 587.33];
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const idx = Math.floor((t / beatSec) * 2) % arp.length;
        const lt = ((t / beatSec) * 2) % 1 * (beatSec / 2);
        const f = arp[idx];
        const env = (1 - Math.exp(-lt * 140)) * Math.exp(-lt * 5.5);
        const s = (Math.sin(2 * Math.PI * f * t) + 0.45 * Math.sin(4 * Math.PI * f * t) * Math.exp(-lt * 9) +
                   0.25 * Math.sin(6 * Math.PI * f * t) * Math.exp(-lt * 14)) * env * 0.42;
        L[i] = s * 0.92;
        R[i] = s * 1.0;
      }
    } else {
      const chord = [130.81, 196.00, 246.94, 329.63, 392.00];
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const swell = Math.sin(Math.PI * (i / len));
        let sl = 0, srVal = 0;
        for (let k = 0; k < chord.length; k++) {
          const f = chord[k];
          sl += Math.sin(2 * Math.PI * (f * 0.998) * t + k);
          srVal += Math.sin(2 * Math.PI * (f * 1.002) * t + k * 0.5);
        }
        L[i] = sl * 0.12 * swell;
        R[i] = srVal * 0.12 * swell;
      }
    }
    return buf;
  }

  // Offline bounce current Rack or Single Toy through mainWasm to downloadable stereo 16-bit WAV
  bounceWav(modeSingle, rackStateJson, singleToyId, singleParams) {
    const w = this.mainWasm;
    if (!w) return null;
    const sr = 48000;
    const targetStem = this.currentStem === 'mic' ? 'drums' : this.currentStem;
    const srcBuf = targetStem === 'file' && this.uploadedBuffer
      ? this.uploadedBuffer
      : (this.loopBuffers.get(targetStem) || this.renderStemBuffer(targetStem, sr, this.bpm));

    const srcRate = srcBuf.sampleRate || sr;
    const ratio = srcRate / sr;
    const rawLen = srcBuf.length;
    const len = ratio === 1 ? rawLen : Math.floor(rawLen / ratio);
    const bypassed = (modeSingle && this.singleBypassed) || (!modeSingle && this.rackBypassed);
    const tailLen = bypassed ? 0 : Math.floor(sr * 1.5);
    const total = len + tailLen;
    const inL = srcBuf.getChannelData(0);
    const inR = srcBuf.numberOfChannels > 1 ? srcBuf.getChannelData(1) : inL;

    const outL = new Float32Array(total);
    const outR = new Float32Array(total);

    if (bypassed) {
      for (let i = 0; i < len; i++) {
        const srcIdx = ratio === 1 ? i : Math.min(rawLen - 1, Math.floor(i * ratio));
        outL[i] = inL[srcIdx];
        outR[i] = inR[srcIdx];
      }
      return encodeStereoWav(outL, outR, sr);
    }

    w._toys_init(sr, 512);
    if (modeSingle) {
      w._toys_single_select(singleToyId);
      singleParams.forEach((v, i) => w._toys_single_set_param(i, v));
    } else if (rackStateJson) {
      const p = this.writeUtf8Main(rackStateJson);
      w._toys_rack_set_state_json(p);
      w._free(p);
    }

    const ptrL = w._malloc(512 * 4);
    const ptrR = w._malloc(512 * 4);

    for (let off = 0; off < total; off += 512) {
      const n = Math.min(512, total - off);
      let h = w.HEAPF32;
      const iL = ptrL >> 2;
      const iR = ptrR >> 2;
      for (let i = 0; i < n; i++) {
        const dstIdx = off + i;
        if (dstIdx < len) {
          const srcIdx = ratio === 1 ? dstIdx : Math.min(rawLen - 1, Math.floor(dstIdx * ratio));
          h[iL + i] = inL[srcIdx];
          h[iR + i] = inR[srcIdx];
        } else {
          h[iL + i] = 0;
          h[iR + i] = 0;
        }
      }
      if (modeSingle) w._toys_single_process(ptrL, ptrR, n, this.bpm, -1);
      else w._toys_rack_process(ptrL, ptrR, n, this.bpm, -1);
      h = w.HEAPF32;
      outL.set(h.subarray(iL, iL + n), off);
      outR.set(h.subarray(iR, iR + n), off);
    }
    w._free(ptrL);
    w._free(ptrR);

    return encodeStereoWav(outL, outR, sr);
  }
}

function encodeStereoWav(left, right, sampleRate) {
  const numFrames = left.length;
  const bytesPerSample = 2;
  const blockAlign = 2 * bytesPerSample;
  const dataSize = numFrames * blockAlign;
  const buf = new ArrayBuffer(44 + dataSize);
  const view = new DataView(buf);
  const writeStr = (off, s) => { for (let i = 0; i < s.length; i++) view.setUint8(off + i, s.charCodeAt(i)); };

  writeStr(0, 'RIFF');
  view.setUint32(4, 36 + dataSize, true);
  writeStr(8, 'WAVE');
  writeStr(12, 'fmt ');
  view.setUint32(16, 16, true);
  view.setUint16(20, 1, true);
  view.setUint16(22, 2, true);
  view.setUint32(24, sampleRate, true);
  view.setUint32(28, sampleRate * blockAlign, true);
  view.setUint16(32, blockAlign, true);
  view.setUint16(34, 16, true);
  writeStr(36, 'data');
  view.setUint32(40, dataSize, true);

  let pos = 44;
  for (let i = 0; i < numFrames; i++) {
    const l = Math.max(-1, Math.min(1, left[i]));
    const r = Math.max(-1, Math.min(1, right[i]));
    view.setInt16(pos, l < 0 ? l * 0x8000 : l * 0x7fff, true); pos += 2;
    view.setInt16(pos, r < 0 ? r * 0x8000 : r * 0x7fff, true); pos += 2;
  }
  return new Blob([buf], { type: 'audio/wav' });
}
