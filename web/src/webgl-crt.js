/**
 * TOYS WebGL2 GPU CRT Optics, Live FFT Spectrum & Oscilloscope Post-Processor
 * Zero-dependency ES module running on the client GPU (WebGL2 GLSL ES 3.00):
 *  - Live 64-bin perceptual log-frequency post-FX FFT spectrum (uAccent + warm gold peak caps)
 *  - Live pre-FX ghost spectrum hairline contour behind post-FX energy
 *  - Glowing anti-aliased SDF phosphor oscilloscope beam tracking live audio waveform
 *  - Multi-frame ping-pong FBO phosphor persistence decay
 *  - Wide 2-ring 9-tap phosphor halation bloom
 *  - Subtle optical barrel curvature (k = 0.022), RGB aperture grille, scanlines,
 *    curved convex glass diagonal specular reflection & cursor-tracking sheen
 *
 * Gracefully removes itself and returns an inert controller if WebGL2 is unavailable.
 */

const VERT_SRC = `#version 300 es
precision highp float;

layout(location = 0) in vec2 aPos;
out vec2 vUv;

void main() {
  vUv = aPos * 0.5 + 0.5;
  gl_Position = vec4(aPos, 0.0, 1.0);
}
`;

// Pass 1: Multi-frame phosphor persistence (bright energy only so dark UI stays razor sharp)
const PERSIST_FRAG_SRC = `#version 300 es
precision highp float;

in vec2 vUv;
out vec4 fragColor;

uniform sampler2D uSrc;
uniform sampler2D uPrev;
uniform float uPersist;

float luma(vec3 c) {
  return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

void main() {
  vec3 curr = texture(uSrc, vUv).rgb;
  if (uPersist <= 0.001) {
    fragColor = vec4(curr, 1.0);
    return;
  }
  vec3 prev = texture(uPrev, vUv).rgb;
  float prevL = luma(prev);
  float brightMask = smoothstep(0.14, 0.58, prevL);
  vec3 trail = prev * (uPersist * brightMask);
  fragColor = vec4(max(curr, trail), 1.0);
}
`;

// Pass 2: Full GPU CRT + Live FFT Spectrum + Phosphor Oscilloscope + Wide Halation Bloom
const CRT_FRAG_SRC = `#version 300 es
precision highp float;

in vec2 vUv;
out vec4 fragColor;

uniform sampler2D uFrame;
uniform sampler2D uAudio; // 256x3 LUMINANCE: row0=outFFT, row1=inFFT, row2=wave
uniform vec2 uTexelSize;
uniform vec3 uAccent;
uniform vec2 uCursor;
uniform float uDpr;
uniform float uReducedMotion;
uniform float uAudioEnergy;

float luma(vec3 c) {
  return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

vec3 extractBright(vec3 c) {
  float l = luma(c);
  float w = smoothstep(0.22, 0.85, l);
  return c * w;
}

vec2 barrelUv(vec2 uv, float k) {
  vec2 c = uv - 0.5;
  float r2 = dot(c, c);
  return c * (1.0 + k * r2 * 2.0) + 0.5;
}

vec3 renderAudioOverlay(vec2 uv) {
  if (uAudioEnergy <= 0.003) return vec3(0.0);

  // Exclude outer left/right meter gutters subtly so LED bars stay crystal clear
  float hMask = smoothstep(0.03, 0.09, uv.x) * (1.0 - smoothstep(0.91, 0.97, uv.x));
  float vPlot = clamp((uv.y - 0.06) / 0.86, 0.0, 1.0);

  // 64 discrete glowing phosphor LED spectrum columns mapped to row 0 (post) & row 1 (pre)
  float colF = uv.x * 64.0;
  float colFrac = fract(colF);
  float colCenter = (floor(colF) + 0.5) / 64.0;
  float barGap = smoothstep(0.09, 0.22, colFrac) * (1.0 - smoothstep(0.78, 0.91, colFrac));

  float outMag = pow(texture(uAudio, vec2(colCenter, 0.1667)).r, 1.25);
  float inMag = pow(texture(uAudio, vec2(colCenter, 0.5000)).r, 1.25);
  float barHeight = outMag * 0.62;
  float inHeight = inMag * 0.62;

  // Segmented phosphor bar body
  float inBar = step(vPlot, barHeight) * barGap;
  float segMod = 0.72 + 0.28 * step(0.22, fract(vPlot * 28.0));
  vec3 warmGold = vec3(0.96, 0.74, 0.34);
  vec3 ivoryCore = vec3(1.0, 0.95, 0.84);
  vec3 barTint = mix(uAccent * 0.88, warmGold, smoothstep(0.32, 0.62, vPlot));
  float barFillAlpha = mix(0.10, 0.30, smoothstep(0.0, max(0.05, barHeight), vPlot));
  vec3 col = barTint * (inBar * segMod * barFillAlpha);

  // Bright peak tip cap on every active FFT column
  float peakDist = abs(vPlot - barHeight);
  float peakCap = smoothstep(0.018, 0.002, peakDist) * barGap * step(0.015, outMag);
  col += ivoryCore * (peakCap * 0.42);

  // Pre-FX ghost spectrum hairline contour behind post-FX spectrum
  float inLine = smoothstep(0.012, 0.002, abs(vPlot - inHeight)) * step(0.015, inMag);
  col += vec3(0.82, 0.86, 0.84) * (inLine * 0.16);

  // Glowing SDF phosphor oscilloscope beam sweeping across CRT centerline
  float waveSample = texture(uAudio, vec2(uv.x, 0.8333)).r * 2.0 - 1.0;
  float waveY = 0.50 + waveSample * 0.34;
  float distW = abs(uv.y - waveY);
  float beamCore = smoothstep(0.0085, 0.0012, distW);
  float beamHalo = exp(-distW * 42.0);
  float energyGain = clamp(0.35 + uAudioEnergy * 1.4, 0.35, 1.0);
  vec3 beamTint = mix(uAccent, ivoryCore, 0.52);
  col += beamTint * (beamCore * 0.44 + beamHalo * 0.12) * energyGain;

  return col * hMask;
}

void main() {
  // Subtle real optical glass barrel curvature (k = 0.022 keeps handles intuitive & aligned)
  vec2 uv = barrelUv(vUv, 0.022);

  vec2 edge = abs(uv - 0.5) * 2.0;
  float maxEdge = max(edge.x, edge.y);
  float frameMask = 1.0 - smoothstep(0.988, 1.008, maxEdge);
  vec2 clampedUv = clamp(uv, 0.0, 1.0);

  vec3 baseCol = texture(uFrame, clampedUv).rgb;

  // Blend GPU FFT spectrum & phosphor oscilloscope behind foreground text/handles so labels stay crisp
  vec3 audioGpu = renderAudioOverlay(clampedUv);
  float fgMask = 1.0 - smoothstep(0.28, 0.72, luma(baseCol));
  vec3 sceneCol = baseCol + audioGpu * mix(0.28, 1.0, fgMask);

  // Wide 2-ring 9-tap phosphor halation bloom (tight core + wide optical tube glow)
  vec2 tIn = uTexelSize * 2.4;
  vec2 tOut = uTexelSize * 7.2;

  vec3 bloomSum = extractBright(sceneCol) * 0.24;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( tIn.x,  tIn.y), 0.0, 1.0)).rgb) * 0.13;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2(-tIn.x,  tIn.y), 0.0, 1.0)).rgb) * 0.13;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( tIn.x, -tIn.y), 0.0, 1.0)).rgb) * 0.13;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2(-tIn.x, -tIn.y), 0.0, 1.0)).rgb) * 0.13;

  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( tOut.x,  0.0), 0.0, 1.0)).rgb) * 0.085;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2(-tOut.x,  0.0), 0.0, 1.0)).rgb) * 0.085;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( 0.0,  tOut.y), 0.0, 1.0)).rgb) * 0.085;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( 0.0, -tOut.y), 0.0, 1.0)).rgb) * 0.085;

  // Add subtle bloom bleed from live FFT/waveform energy
  bloomSum += extractBright(audioGpu) * 0.52;

  float bLuma = luma(bloomSum);
  vec3 warmIvory = vec3(1.0, 0.955, 0.855);
  vec3 tintedBloom = mix(bloomSum, bloomSum * (uAccent * 1.18 + vec3(0.20)), 0.45);
  tintedBloom += warmIvory * (max(bLuma - 0.24, 0.0) * 0.24);
  float bloomGain = mix(0.62, 0.34, uReducedMotion);

  // Fine horizontal scanlines + subtle physical-pixel RGB aperture grille
  float dpr = max(1.0, uDpr);
  float scanPitch = 3.14159265 / max(1.0, dpr * 0.92);
  float scan = 1.0 - 0.075 * (0.5 - 0.5 * cos(gl_FragCoord.y * scanPitch));

  float sub = mod(floor(gl_FragCoord.x), 3.0);
  vec3 grille = vec3(
    sub < 0.5 ? 1.028 : 0.986,
    (sub >= 0.5 && sub < 1.5) ? 1.028 : 0.986,
    sub >= 1.5 ? 1.028 : 0.986
  );

  // Deep sculpted CRT inner bezel vignette
  vec2 vPos = (vUv - 0.5) * 2.0;
  float vigDist = dot(vPos * vec2(0.84, 0.92), vPos * vec2(0.84, 0.92));
  float vignette = 1.0 - smoothstep(0.50, 1.85, vigDist) * 0.34;

  // Diagonal curved convex glass reflection ribbon + cursor-tracking studio sheen
  float diag = vUv.x * 0.72 + (1.0 - vUv.y) * 0.95;
  float glassRibbon = exp(-pow((diag - 0.56) * 4.4, 2.0)) * 0.055;
  float rimCatch = smoothstep(0.82, 0.99, vUv.y) * (1.0 - smoothstep(0.45, 0.95, vUv.x)) * 0.08;
  vec2 sheenCenter = mix(vec2(0.24, 0.80), clamp(uCursor, 0.0, 1.0), 0.25);
  vec2 dSheen = (vUv - sheenCenter) * vec2(0.75, 1.25);
  float sheen = exp(-dot(dSheen, dSheen) * 4.8) * 0.062;
  vec3 arTint = mix(vec3(1.0, 0.97, 0.90), vec3(0.84, 0.93, 0.95), clamp(vUv.x * 0.55 + (1.0 - vUv.y) * 0.45, 0.0, 1.0));

  vec3 glassCol = (sceneCol * grille * scan * vignette)
    + (tintedBloom * bloomGain)
    + (arTint * (sheen + glassRibbon + rimCatch));
  vec3 bezelCol = vec3(0.024, 0.027, 0.030);
  vec3 outRgb = mix(bezelCol, glassCol, frameMask);

  fragColor = vec4(clamp(outRgb, 0.0, 1.0), 1.0);
}
`;

function clamp(v, lo, hi) {
  return v < lo ? lo : v > hi ? hi : v;
}

function parseHexColor(hex) {
  if (!hex || typeof hex !== 'string') return [0.831, 0.549, 0.220];
  const clean = hex.replace('#', '').trim();
  const full = clean.length === 3
    ? clean[0] + clean[0] + clean[1] + clean[1] + clean[2] + clean[2]
    : clean.padEnd(6, '0').slice(0, 6);
  const n = parseInt(full, 16);
  if (Number.isNaN(n)) return [0.831, 0.549, 0.220];
  return [((n >> 16) & 255) / 255, ((n >> 8) & 255) / 255, (n & 255) / 255];
}

function makeInertOverlay() {
  return {
    canvas: null,
    isActive: () => false,
    setAccent() {},
    setCursor() {},
    setReducedMotion() {},
    setAudioData() {},
    getGpuStats: () => ({ active: false, liveAudioFrames: 0, maxSpectrumEnergy: 0 }),
    compositeFrame() {},
    resize() {},
    destroy() {},
  };
}

function compileShader(gl, type, source) {
  const shader = gl.createShader(type);
  if (!shader) return null;
  gl.shaderSource(shader, source);
  gl.compileShader(shader);
  if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) {
    gl.deleteShader(shader);
    return null;
  }
  return shader;
}

function createProgram(gl, vertSrc, fragSrc) {
  const vs = compileShader(gl, gl.VERTEX_SHADER, vertSrc);
  const fs = compileShader(gl, gl.FRAGMENT_SHADER, fragSrc);
  if (!vs || !fs) {
    if (vs) gl.deleteShader(vs);
    if (fs) gl.deleteShader(fs);
    return null;
  }
  const prog = gl.createProgram();
  if (!prog) {
    gl.deleteShader(vs);
    gl.deleteShader(fs);
    return null;
  }
  gl.attachShader(prog, vs);
  gl.attachShader(prog, fs);
  gl.linkProgram(prog);
  gl.deleteShader(vs);
  gl.deleteShader(fs);
  if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
    gl.deleteProgram(prog);
    return null;
  }
  return prog;
}

function createConfiguredTexture(gl, w, h) {
  const tex = gl.createTexture();
  if (!tex) return null;
  gl.bindTexture(gl.TEXTURE_2D, tex);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
  if (w > 0 && h > 0) {
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
  }
  return tex;
}

/**
 * Creates a WebGL2 GPU CRT optics, live FFT spectrum & oscilloscope overlay over sourceCanvas.
 * @param {HTMLCanvasElement} sourceCanvas
 */
export function createWebGlCrtOverlay(sourceCanvas) {
  if (!sourceCanvas || typeof document === 'undefined' || typeof window === 'undefined') {
    return makeInertOverlay();
  }
  const parent = sourceCanvas.parentElement;
  if (!parent) return makeInertOverlay();

  let changedParentPosition = false;
  let prevInlinePosition = '';
  try {
    const computed = window.getComputedStyle(parent);
    if (computed && computed.position === 'static') {
      prevInlinePosition = parent.style.position;
      parent.style.position = 'relative';
      changedParentPosition = true;
    }
  } catch (_) { /* noop */ }

  const restoreParentPosition = () => {
    if (changedParentPosition && parent) {
      parent.style.position = prevInlinePosition;
      changedParentPosition = false;
    }
  };

  const overlay = document.createElement('canvas');
  overlay.className = 'viz-webgl-overlay';
  overlay.setAttribute('aria-hidden', 'true');
  overlay.style.cssText = 'position:absolute;inset:0;width:100%;height:100%;pointer-events:none;z-index:2;display:block;';

  try {
    if (typeof sourceCanvas.insertAdjacentElement === 'function') {
      sourceCanvas.insertAdjacentElement('afterend', overlay);
    } else {
      parent.appendChild(overlay);
    }
  } catch (_) {
    restoreParentPosition();
    return makeInertOverlay();
  }

  let gl = null;
  try {
    gl = overlay.getContext('webgl2', {
      alpha: true,
      premultipliedAlpha: true,
      antialias: false,
      powerPreference: 'high-performance',
      preserveDrawingBuffer: false,
    });
  } catch (_) {
    gl = null;
  }

  if (!gl) {
    overlay.remove();
    restoreParentPosition();
    return makeInertOverlay();
  }

  let destroyed = false;
  let contextLost = false;
  let ready = false;
  let curW = Math.max(1, Math.round(sourceCanvas.clientWidth || sourceCanvas.width || 320));
  let curH = Math.max(1, Math.round(sourceCanvas.clientHeight || sourceCanvas.height || 180));
  let curDpr = clamp(window.devicePixelRatio || 1, 1, 2);
  let pxW = Math.max(1, Math.round(curW * curDpr));
  let pxH = Math.max(1, Math.round(curH * curDpr));
  let accentRgb = parseHexColor('#d48c38');
  let cursorNx = 0.28;
  let cursorNy = 0.76;
  let reducedMotion = window.matchMedia
    ? window.matchMedia('(prefers-reduced-motion: reduce)').matches
    : false;

  // Live audio GPU texture backing (256x3 LUMINANCE)
  const audioData = new Uint8Array(256 * 3);
  audioData.fill(0);
  audioData.fill(128, 512, 768);
  let audioDirty = true;
  let audioEnergy = 0;
  let liveAudioFrames = 0;
  let maxSpectrumEnergy = 0;

  let vao = null;
  let vbo = null;
  let persistProg = null;
  let crtProg = null;
  let srcTex = null;
  let audioTex = null;
  let pingTex = [null, null];
  let pingFbo = [null, null];
  let pingIdx = 0;
  let hasPrevFrame = false;

  let uPersistSrc = null;
  let uPersistPrev = null;
  let uPersistAmt = null;
  let uCrtFrame = null;
  let uCrtAudio = null;
  let uCrtTexel = null;
  let uCrtAccent = null;
  let uCrtCursor = null;
  let uCrtDpr = null;
  let uCrtReduced = null;
  let uCrtEnergy = null;

  const disposeGlResources = () => {
    ready = false;
    if (!gl || contextLost) {
      vao = null;
      vbo = null;
      persistProg = null;
      crtProg = null;
      srcTex = null;
      audioTex = null;
      pingTex = [null, null];
      pingFbo = [null, null];
      return;
    }
    try {
      if (srcTex) gl.deleteTexture(srcTex);
      if (audioTex) gl.deleteTexture(audioTex);
      for (let i = 0; i < 2; i += 1) {
        if (pingTex[i]) gl.deleteTexture(pingTex[i]);
        if (pingFbo[i]) gl.deleteFramebuffer(pingFbo[i]);
      }
      if (vbo) gl.deleteBuffer(vbo);
      if (vao) gl.deleteVertexArray(vao);
      if (persistProg) gl.deleteProgram(persistProg);
      if (crtProg) gl.deleteProgram(crtProg);
    } catch (_) { /* noop */ }
    vao = null;
    vbo = null;
    persistProg = null;
    crtProg = null;
    srcTex = null;
    audioTex = null;
    pingTex = [null, null];
    pingFbo = [null, null];
  };

  const allocatePingPong = (w, h) => {
    if (!gl || contextLost) return false;
    for (let i = 0; i < 2; i += 1) {
      if (pingTex[i]) gl.deleteTexture(pingTex[i]);
      if (pingFbo[i]) gl.deleteFramebuffer(pingFbo[i]);
      const tex = createConfiguredTexture(gl, w, h);
      const fbo = gl.createFramebuffer();
      if (!tex || !fbo) {
        if (tex) gl.deleteTexture(tex);
        if (fbo) gl.deleteFramebuffer(fbo);
        return false;
      }
      gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
      if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE) {
        gl.deleteTexture(tex);
        gl.deleteFramebuffer(fbo);
        gl.bindFramebuffer(gl.FRAMEBUFFER, null);
        return false;
      }
      gl.viewport(0, 0, w, h);
      gl.clearColor(0, 0, 0, 0);
      gl.clear(gl.COLOR_BUFFER_BIT);
      pingTex[i] = tex;
      pingFbo[i] = fbo;
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    hasPrevFrame = false;
    pingIdx = 0;
    return true;
  };

  const initResources = () => {
    try {
      disposeGlResources();
      persistProg = createProgram(gl, VERT_SRC, PERSIST_FRAG_SRC);
      crtProg = createProgram(gl, VERT_SRC, CRT_FRAG_SRC);
      if (!persistProg || !crtProg) {
        disposeGlResources();
        return false;
      }

      uPersistSrc = gl.getUniformLocation(persistProg, 'uSrc');
      uPersistPrev = gl.getUniformLocation(persistProg, 'uPrev');
      uPersistAmt = gl.getUniformLocation(persistProg, 'uPersist');

      uCrtFrame = gl.getUniformLocation(crtProg, 'uFrame');
      uCrtAudio = gl.getUniformLocation(crtProg, 'uAudio');
      uCrtTexel = gl.getUniformLocation(crtProg, 'uTexelSize');
      uCrtAccent = gl.getUniformLocation(crtProg, 'uAccent');
      uCrtCursor = gl.getUniformLocation(crtProg, 'uCursor');
      uCrtDpr = gl.getUniformLocation(crtProg, 'uDpr');
      uCrtReduced = gl.getUniformLocation(crtProg, 'uReducedMotion');
      uCrtEnergy = gl.getUniformLocation(crtProg, 'uAudioEnergy');

      vao = gl.createVertexArray();
      vbo = gl.createBuffer();
      if (!vao || !vbo) {
        disposeGlResources();
        return false;
      }
      gl.bindVertexArray(vao);
      gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
      gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]), gl.STATIC_DRAW);
      gl.enableVertexAttribArray(0);
      gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
      gl.bindVertexArray(null);

      srcTex = createConfiguredTexture(gl, 0, 0);
      audioTex = gl.createTexture();
      if (!srcTex || !audioTex) {
        disposeGlResources();
        return false;
      }
      gl.bindTexture(gl.TEXTURE_2D, audioTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.LUMINANCE, 256, 3, 0, gl.LUMINANCE, gl.UNSIGNED_BYTE, audioData);
      audioDirty = false;

      overlay.width = pxW;
      overlay.height = pxH;
      if (!allocatePingPong(pxW, pxH)) {
        disposeGlResources();
        return false;
      }

      gl.disable(gl.DEPTH_TEST);
      gl.disable(gl.BLEND);
      ready = true;
      return true;
    } catch (_) {
      disposeGlResources();
      return false;
    }
  };

  const onContextLost = (e) => {
    if (e && typeof e.preventDefault === 'function') e.preventDefault();
    contextLost = true;
    ready = false;
    hasPrevFrame = false;
    overlay.style.opacity = '0';
  };

  const onContextRestored = () => {
    if (destroyed) return;
    contextLost = false;
    if (initResources()) {
      overlay.style.opacity = '1';
      compositeFrame(0);
    } else {
      overlay.style.opacity = '0';
    }
  };

  overlay.addEventListener('webglcontextlost', onContextLost, false);
  overlay.addEventListener('webglcontextrestored', onContextRestored, false);

  if (!initResources()) {
    overlay.removeEventListener('webglcontextlost', onContextLost, false);
    overlay.removeEventListener('webglcontextrestored', onContextRestored, false);
    overlay.remove();
    restoreParentPosition();
    return makeInertOverlay();
  }

  function setAudioData(outBins64, inBins64, wave256, energy = 0) {
    if (destroyed) return;
    if (outBins64 && outBins64.length >= 64) {
      for (let i = 0; i < 64; i += 1) {
        const vOut = outBins64[i];
        const vIn = inBins64 && inBins64.length >= 64 ? inBins64[i] : 0;
        const base = i * 4;
        audioData[base] = audioData[base + 1] = audioData[base + 2] = audioData[base + 3] = vOut;
        audioData[256 + base] = audioData[256 + base + 1] = audioData[256 + base + 2] = audioData[256 + base + 3] = vIn;
      }
    }
    if (wave256 && wave256.length >= 256) {
      audioData.set(wave256.subarray(0, 256), 512);
    }
    audioEnergy = clamp(Number(energy) || 0, 0, 1);
    if (audioEnergy > maxSpectrumEnergy) maxSpectrumEnergy = audioEnergy;
    if (audioEnergy > 0.005) liveAudioFrames += 1;
    audioDirty = true;
  }

  function resize(w, h, dpr = 1) {
    if (destroyed) return;
    const nextW = Math.max(1, Math.round(Number(w) || 1));
    const nextH = Math.max(1, Math.round(Number(h) || 1));
    const nextDpr = clamp(Number(dpr) || 1, 1, 2);
    const nextPxW = Math.max(1, Math.round(nextW * nextDpr));
    const nextPxH = Math.max(1, Math.round(nextH * nextDpr));
    curW = nextW;
    curH = nextH;
    curDpr = nextDpr;
    if (nextPxW === pxW && nextPxH === pxH && overlay.width === pxW && overlay.height === pxH) {
      return;
    }
    pxW = nextPxW;
    pxH = nextPxH;
    overlay.width = pxW;
    overlay.height = pxH;
    if (!ready || contextLost) return;
    try {
      if (!allocatePingPong(pxW, pxH)) {
        ready = false;
        overlay.style.opacity = '0';
      }
    } catch (_) {
      ready = false;
      overlay.style.opacity = '0';
    }
  }

  function compositeFrame(dt = 0) {
    if (destroyed || !ready || contextLost || !gl) return;
    if (sourceCanvas.width <= 0 || sourceCanvas.height <= 0) return;

    try {
      const readIdx = pingIdx;
      const writeIdx = 1 - pingIdx;

      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, srcTex);
      gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, true);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, sourceCanvas);
      gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false);

      if (audioDirty && audioTex) {
        gl.activeTexture(gl.TEXTURE2);
        gl.bindTexture(gl.TEXTURE_2D, audioTex);
        gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
        gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 256, 3, gl.LUMINANCE, gl.UNSIGNED_BYTE, audioData);
        audioDirty = false;
      }

      const safeDt = Number.isFinite(dt) ? dt : 0;
      const persist = (!reducedMotion && hasPrevFrame && safeDt > 0.001 && safeDt <= 0.12)
        ? clamp(Math.exp(-safeDt * 24.0), 0.0, 0.68)
        : 0.0;

      gl.bindVertexArray(vao);
      gl.viewport(0, 0, pxW, pxH);

      // Pass 1: Update persistence FBO
      gl.bindFramebuffer(gl.FRAMEBUFFER, pingFbo[writeIdx]);
      gl.useProgram(persistProg);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, srcTex);
      gl.uniform1i(uPersistSrc, 0);
      gl.activeTexture(gl.TEXTURE1);
      gl.bindTexture(gl.TEXTURE_2D, pingTex[readIdx]);
      gl.uniform1i(uPersistPrev, 1);
      gl.uniform1f(uPersistAmt, persist);
      gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);

      pingIdx = writeIdx;
      hasPrevFrame = true;

      // Pass 2: Full CRT optical composite + live GPU FFT spectrum & oscilloscope
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.clearColor(0, 0, 0, 0);
      gl.clear(gl.COLOR_BUFFER_BIT);
      gl.useProgram(crtProg);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, pingTex[pingIdx]);
      gl.uniform1i(uCrtFrame, 0);
      gl.activeTexture(gl.TEXTURE2);
      gl.bindTexture(gl.TEXTURE_2D, audioTex);
      gl.uniform1i(uCrtAudio, 2);
      gl.uniform2f(uCrtTexel, 1 / pxW, 1 / pxH);
      gl.uniform3f(uCrtAccent, accentRgb[0], accentRgb[1], accentRgb[2]);
      gl.uniform2f(uCrtCursor, cursorNx, cursorNy);
      gl.uniform1f(uCrtDpr, curDpr);
      gl.uniform1f(uCrtReduced, reducedMotion ? 1.0 : 0.0);
      gl.uniform1f(uCrtEnergy, audioEnergy);
      gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);

      gl.bindVertexArray(null);
      if (overlay.style.opacity !== '1') overlay.style.opacity = '1';
    } catch (_) {
      ready = false;
      overlay.style.opacity = '0';
    }
  }

  return {
    canvas: overlay,
    isActive() {
      return !destroyed && ready && !contextLost;
    },
    setAccent(hex) {
      accentRgb = parseHexColor(hex);
    },
    setCursor(nx, ny) {
      if (Number.isFinite(nx)) cursorNx = clamp(nx, 0, 1);
      if (Number.isFinite(ny)) cursorNy = clamp(ny, 0, 1);
    },
    setReducedMotion(flag) {
      reducedMotion = Boolean(flag);
      if (reducedMotion) hasPrevFrame = false;
    },
    setAudioData,
    getGpuStats() {
      return {
        active: !destroyed && ready && !contextLost,
        liveAudioFrames,
        maxSpectrumEnergy,
      };
    },
    compositeFrame,
    resize,
    destroy() {
      if (destroyed) return;
      destroyed = true;
      overlay.removeEventListener('webglcontextlost', onContextLost, false);
      overlay.removeEventListener('webglcontextrestored', onContextRestored, false);
      disposeGlResources();
      if (overlay.parentElement) overlay.parentElement.removeChild(overlay);
      restoreParentPosition();
    },
  };
}
