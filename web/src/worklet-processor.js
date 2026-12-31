import initToysWasm from './wasm/toys_dsp.js?v=1.0.0-b26';

class ToysWorkletProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    this.ready = false;
    this.modeSingle = false;
    this.singleBypassed = false;
    this.singleBypassGain = 0.0;
    this.rackBypassed = false;
    this.rackBypassGain = 0.0;
    this.bypassSlew = 1.0 - Math.exp(-1.0 / (0.005 * (typeof sampleRate === 'number' && sampleRate > 0 ? sampleRate : 48000)));
    this.dryL = new Float32Array(512);
    this.dryR = new Float32Array(512);
    this.bypOutPeakL = 0.0;
    this.bypOutPeakR = 0.0;
    this.bypOutRmsL = 0.0;
    this.bypOutRmsR = 0.0;
    this.bpm = 120.0;
    this.midiNote = -1;
    this.blockSize = 128;
    this.meterCounter = 0;

    this.wasm = null;
    this.inPtrL = 0;
    this.inPtrR = 0;
    this.meterPtr = 0;
    this.pendingMsgs = [];

    this.port.onmessage = (event) => {
      if (!this.ready) {
        this.pendingMsgs.push(event.data);
      } else {
        this.handleMessage(event.data);
      }
    };

    const wasmBytes = options?.processorOptions?.wasmBytes;
    if (!(wasmBytes instanceof ArrayBuffer) || wasmBytes.byteLength === 0) {
      this.port.postMessage({ type: 'error', error: 'Invalid or empty Wasm binary buffer' });
      return;
    }

    initToysWasm({
      wasmBinary: wasmBytes,
      instantiateWasm: (imports, successCallback) => {
        WebAssembly.instantiate(wasmBytes, imports)
          .then(({ instance }) => successCallback(instance))
          .catch((err) => {
            this.port.postMessage({ type: 'error', error: String(err) });
          });
        return {};
      },
    })
      .then((mod) => {
        if (
          !mod ||
          typeof mod._toys_init !== 'function' ||
          typeof mod._toys_rack_process !== 'function' ||
          typeof mod._toys_single_process !== 'function'
        ) {
          this.port.postMessage({ type: 'error', error: 'Wasm module missing required DSP exports' });
          return;
        }
        this.wasm = mod;
        this.wasm._toys_init(sampleRate, 512);
        this.inPtrL = this.wasm._malloc(512 * 4);
        this.inPtrR = this.wasm._malloc(512 * 4);
        this.meterPtr = this.wasm._malloc(52 * 4);
        this.ready = true;

        for (const m of this.pendingMsgs) this.handleMessage(m);
        this.pendingMsgs = [];
        this.port.postMessage({ type: 'ready' });
      })
      .catch((err) => {
        this.port.postMessage({ type: 'error', error: String(err) });
      });
  }

  writeUtf8(str) {
    const len = this.wasm.lengthBytesUTF8(str) + 1;
    const ptr = this.wasm._malloc(len);
    this.wasm.stringToUTF8(str, ptr, len);
    return ptr;
  }

  handleMessage(msg) {
    const w = this.wasm;
    if (!msg || !w) return;
    switch (msg.type) {
      case 'mode':
        this.modeSingle = Boolean(msg.single);
        break;
      case 'bpm':
        this.bpm = Number(msg.bpm) || 120.0;
        break;
      case 'midi':
        this.midiNote = Number.isFinite(msg.note) ? msg.note : -1;
        break;
      case 'reset':
        w._toys_reset();
        break;
      case 'rackGlobal':
        w._toys_rack_set_global(msg.idx, msg.val);
        break;
      case 'rackLoadPreset':
        w._toys_rack_load_preset(msg.presetIdx);
        this.postRackState();
        break;
      case 'rackAddSlot':
        w._toys_rack_add_slot(msg.toyId);
        this.postRackState();
        break;
      case 'rackRemoveSlot':
        w._toys_rack_remove_slot(msg.slotIdx);
        this.postRackState();
        break;
      case 'rackClear':
        w._toys_rack_clear_slots();
        this.postRackState();
        break;
      case 'rackMoveSlot':
        w._toys_rack_move_slot(msg.fromIdx, msg.toIdx);
        this.postRackState();
        break;
      case 'rackSlotBypass':
        w._toys_rack_set_slot_bypass(msg.slotIdx, msg.bypassed ? 1 : 0);
        break;
      case 'rackSlotSolo':
        w._toys_rack_set_slot_solo(msg.slotIdx, msg.solo ? 1 : 0);
        break;
      case 'rackSlotMix':
        w._toys_rack_set_slot_mix(msg.slotIdx, msg.mix);
        break;
      case 'rackSlotParam':
        w._toys_rack_set_slot_param(msg.slotIdx, msg.paramIdx, msg.val);
        break;
      case 'rackGetState':
        this.postRackState();
        break;
      case 'rackSetState': {
        const ptr = this.writeUtf8(msg.json || '');
        const ok = w._toys_rack_set_state_json(ptr);
        w._free(ptr);
        if (!msg.silent || !ok) {
          this.postRackState();
          this.port.postMessage({ type: 'importResult', ok: Boolean(ok) });
        }
        break;
      }
      case 'singleSelect':
        w._toys_single_select(msg.toyId);
        break;
      case 'singleParam':
        w._toys_single_set_param(msg.paramIdx, msg.val);
        break;
      case 'singleLoadPreset':
        w._toys_single_load_preset(msg.presetIdx);
        break;
      case 'singleBypass':
        this.singleBypassed = Boolean(msg.bypassed);
        break;
      case 'rackBypass':
        this.rackBypassed = Boolean(msg.bypassed);
        break;
      default:
        break;
    }
  }

  postRackState() {
    const ptr = this.wasm._toys_rack_get_state_json();
    const json = this.wasm.UTF8ToString(ptr);
    this.port.postMessage({ type: 'rackState', json });
  }

  process(inputs, outputs) {
    const input = inputs[0];
    const output = outputs[0];
    if (!output || output.length === 0) return true;

    const outL = output[0];
    const outR = output[1] || output[0];
    const n = outL.length;

    const inL = input && input[0] ? input[0] : null;
    const inR = input && input[1] ? input[1] : inL;

    if (!this.ready || !this.wasm || n > 512) {
      if (inL) outL.set(inL);
      else outL.fill(0);
      if (outR !== outL) {
        if (inR) outR.set(inR);
        else outR.fill(0);
      }
      return true;
    }

    // Preserve dry input for click-free 5ms single/rack bypass crossfade
    if (inL) this.dryL.set(inL.subarray(0, n), 0);
    else this.dryL.fill(0, 0, n);
    if (inR) this.dryR.set(inR.subarray(0, n), 0);
    else this.dryR.fill(0, 0, n);

    // Re-read HEAPF32 fresh in case ALLOW_MEMORY_GROWTH resized Wasm memory.
    let heapF32 = this.wasm.HEAPF32;
    const idxL = this.inPtrL >> 2;
    const idxR = this.inPtrR >> 2;

    if (inL) heapF32.set(inL, idxL);
    else heapF32.fill(0, idxL, idxL + n);

    if (inR) heapF32.set(inR, idxR);
    else heapF32.fill(0, idxR, idxR + n);

    // Process entire contiguous block in one single JS->Wasm call so DSP buffers remain warm!
    if (this.modeSingle) {
      this.wasm._toys_single_process(this.inPtrL, this.inPtrR, n, this.bpm, this.midiNote);
    } else {
      this.wasm._toys_rack_process(this.inPtrL, this.inPtrR, n, this.bpm, this.midiNote);
    }

    heapF32 = this.wasm.HEAPF32;
    outL.set(heapF32.subarray(idxL, idxL + n));
    if (outR !== outL) outR.set(heapF32.subarray(idxR, idxR + n));

    const targetByp = (this.modeSingle ? this.singleBypassed : this.rackBypassed) ? 1.0 : 0.0;
    let g = this.modeSingle ? this.singleBypassGain : this.rackBypassGain;
    if (g !== targetByp || g > 1e-5) {
      const slew = this.bypassSlew;
      const dL = this.dryL;
      const dR = this.dryR;
      const stereo = outR !== outL;
      let pkL = 0.0;
      let pkR = 0.0;
      let sumSqL = 0.0;
      let sumSqR = 0.0;
      for (let i = 0; i < n; i += 1) {
        g += (targetByp - g) * slew;
        const wet = 1.0 - g;
        const sL = outL[i] * wet + dL[i] * g;
        outL[i] = sL;
        const aL = Math.abs(sL);
        if (aL > pkL) pkL = aL;
        sumSqL += sL * sL;
        if (stereo) {
          const sR = outR[i] * wet + dR[i] * g;
          outR[i] = sR;
          const aR = Math.abs(sR);
          if (aR > pkR) pkR = aR;
          sumSqR += sR * sR;
        }
      }
      if (Math.abs(targetByp - g) < 1e-4) g = targetByp;
      if (this.modeSingle) this.singleBypassGain = g;
      else this.rackBypassGain = g;
      if (!stereo) {
        pkR = pkL;
        sumSqR = sumSqL;
      }
      if (pkL > this.bypOutPeakL) this.bypOutPeakL = pkL;
      if (pkR > this.bypOutPeakR) this.bypOutPeakR = pkR;
      const invN = n > 0 ? 1.0 / n : 0.0;
      this.bypOutRmsL = Math.sqrt(sumSqL * invN);
      this.bypOutRmsR = Math.sqrt(sumSqR * invN);
    } else {
      this.bypOutPeakL = 0.0;
      this.bypOutPeakR = 0.0;
    }

    // Emit meter telemetry ~62.5 fps at 48 kHz
    if (++this.meterCounter >= 6) {
      this.meterCounter = 0;
      this.wasm._toys_get_meters(this.modeSingle ? 1 : 0, this.meterPtr);
      heapF32 = this.wasm.HEAPF32;
      const mIdx = this.meterPtr >> 2;
      const meters = heapF32.slice(mIdx, mIdx + 52);
      const effG = this.modeSingle ? this.singleBypassGain : this.rackBypassGain;
      if (effG > 0.001) {
        const wetScale = Math.max(0.0, 1.0 - effG);
        meters[2] = this.bypOutPeakL;
        meters[3] = this.bypOutPeakR;
        meters[6] = this.bypOutRmsL;
        meters[7] = this.bypOutRmsR;
        meters[8] *= wetScale;
        meters[10] *= wetScale;
        if (!this.modeSingle) {
          for (let s = 12; s < 20; s += 1) meters[s] *= wetScale;
        }
      }
      this.bypOutPeakL = 0.0;
      this.bypOutPeakR = 0.0;
      this.port.postMessage({ type: 'meters', data: meters }, [meters.buffer]);
    }
    return true;
  }
}

registerProcessor('toys-worklet-processor', ToysWorkletProcessor);
