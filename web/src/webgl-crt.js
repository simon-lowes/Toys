/**
 * TOYS WebGL2 GPU CRT Optics & Phosphor Post-Processor
 * Zero-dependency ES module providing subtle optical barrel curvature,
 * 9-tap multi-ring phosphor halation bloom, aperture-grille/scanline texture,
 * cursor-tracking anti-reflective glass coating sheen, inner bezel vignette,
 * and frame-rate-independent phosphor persistence via ping-pong FBOs.
 *
 * Designed to composite cleanly over a live 2D canvas without double-alpha
 * muddiness; on WebGL2 unavailability, shader error, or context loss it removes
 * itself and returns an inert controller so the 2D canvas remains visible.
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

// Pass 1: Phosphor persistence decay (bright energy only so dark UI/text stays crisp)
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
  float brightMask = smoothstep(0.20, 0.62, prevL);
  vec3 trail = prev * (uPersist * brightMask);
  fragColor = vec4(max(curr, trail), 1.0);
}
`;

// Pass 2: Full optical CRT composite (micro-refraction, 9-tap bloom, grille, sheen, vignette)
const CRT_FRAG_SRC = `#version 300 es
precision highp float;

in vec2 vUv;
out vec4 fragColor;

uniform sampler2D uFrame;
uniform vec2 uTexelSize;
uniform vec3 uAccent;
uniform vec2 uCursor;
uniform float uDpr;
uniform float uReducedMotion;

float luma(vec3 c) {
  return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

vec3 extractBright(vec3 c) {
  float l = luma(c);
  float w = smoothstep(0.28, 0.88, l);
  return c * w;
}

vec2 barrelUv(vec2 uv, float k) {
  vec2 c = uv - 0.5;
  float r2 = dot(c, c);
  return c * (1.0 + k * r2 * 2.0) + 0.5;
}

void main() {
  // Ultra-subtle optical glass curvature micro-refraction (k = 0.012 keeps handles aligned)
  vec2 uv = barrelUv(vUv, 0.012);

  // Clean outer bezel mask when curvature nudges corner pixels slightly outside [0, 1]
  vec2 edge = abs(uv - 0.5) * 2.0;
  float maxEdge = max(edge.x, edge.y);
  float frameMask = 1.0 - smoothstep(0.992, 1.008, maxEdge);
  vec2 clampedUv = clamp(uv, 0.0, 1.0);

  vec3 baseCol = texture(uFrame, clampedUv).rgb;

  // 9-tap multi-ring phosphor halation bloom (center + 4 inner diagonal + 4 outer cardinal)
  vec2 tIn = uTexelSize * 1.6;
  vec2 tOut = uTexelSize * 4.2;

  vec3 bloomSum = extractBright(baseCol) * 0.24;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( tIn.x,  tIn.y), 0.0, 1.0)).rgb) * 0.14;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2(-tIn.x,  tIn.y), 0.0, 1.0)).rgb) * 0.14;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( tIn.x, -tIn.y), 0.0, 1.0)).rgb) * 0.14;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2(-tIn.x, -tIn.y), 0.0, 1.0)).rgb) * 0.14;

  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( tOut.x,  0.0), 0.0, 1.0)).rgb) * 0.09;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2(-tOut.x,  0.0), 0.0, 1.0)).rgb) * 0.09;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( 0.0,  tOut.y), 0.0, 1.0)).rgb) * 0.09;
  bloomSum += extractBright(texture(uFrame, clamp(clampedUv + vec2( 0.0, -tOut.y), 0.0, 1.0)).rgb) * 0.09;

  // Soft accent halation + warm ivory tungsten filament core
  float bLuma = luma(bloomSum);
  vec3 warmIvory = vec3(1.0, 0.955, 0.855);
  vec3 tintedBloom = mix(bloomSum, bloomSum * (uAccent * 1.15 + vec3(0.20)), 0.42);
  tintedBloom += warmIvory * (max(bLuma - 0.32, 0.0) * 0.16);
  float bloomGain = mix(0.32, 0.22, uReducedMotion);

  // Fine horizontal scanlines + subtle physical-pixel RGB aperture grille
  float dpr = max(1.0, uDpr);
  float scanPitch = 3.14159265 / max(1.0, dpr * 0.9);
  float scan = 1.0 - 0.045 * (0.5 - 0.5 * cos(gl_FragCoord.y * scanPitch));

  float sub = mod(floor(gl_FragCoord.x), 3.0);
  vec3 grille = vec3(
    sub < 0.5 ? 1.016 : 0.992,
    (sub >= 0.5 && sub < 1.5) ? 1.016 : 0.992,
    sub >= 1.5 ? 1.016 : 0.992
  );

  // Crisp inner CRT bezel vignette
  vec2 vPos = (vUv - 0.5) * 2.0;
  float vigDist = dot(vPos * vec2(0.86, 0.94), vPos * vec2(0.86, 0.94));
  float vignette = 1.0 - smoothstep(0.58, 1.88, vigDist) * 0.24;

  // Cursor-tracking anti-reflective glass coating sheen (anchored toward 315 deg studio key light)
  vec2 sheenCenter = mix(vec2(0.28, 0.78), clamp(uCursor, 0.0, 1.0), 0.28);
  vec2 dSheen = (vUv - sheenCenter) * vec2(0.75, 1.28);
  float sheen = exp(-dot(dSheen, dSheen) * 5.2) * 0.048;
  vec3 arTint = mix(vec3(1.0, 0.97, 0.90), vec3(0.84, 0.93, 0.95), clamp(vUv.x * 0.55 + (1.0 - vUv.y) * 0.45, 0.0, 1.0));

  vec3 glassCol = (baseCol * grille * scan * vignette) + (tintedBloom * bloomGain) + (arTint * sheen);
  vec3 bezelCol = vec3(0.028, 0.031, 0.034);
  vec3 outRgb = mix(bezelCol, glassCol, frameMask);

  fragColor = vec4(clamp(outRgb, 0.0, 1.0), 1.0);
}
`;

function clamp(v, lo, hi) {
  return v < lo ? lo : v > hi ? hi : v;
}

function parseHexColor(hex) {
  if (!hex || typeof hex !== 'string') return [0.831, 0.549, 0.220]; // #d48c38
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
 * Creates a WebGL2 GPU CRT optics & phosphor post-processing overlay over sourceCanvas.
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
  } catch (_) {
    // Proceed without forcing position if getComputedStyle fails
  }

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
  let cursorNx = 0.35;
  let cursorNy = 0.72;
  let reducedMotion = window.matchMedia
    ? window.matchMedia('(prefers-reduced-motion: reduce)').matches
    : false;

  // WebGL resources
  let vao = null;
  let vbo = null;
  let persistProg = null;
  let crtProg = null;
  let srcTex = null;
  let pingTex = [null, null];
  let pingFbo = [null, null];
  let pingIdx = 0;
  let hasPrevFrame = false;

  // Uniform locations
  let uPersistSrc = null;
  let uPersistPrev = null;
  let uPersistAmt = null;
  let uCrtFrame = null;
  let uCrtTexel = null;
  let uCrtAccent = null;
  let uCrtCursor = null;
  let uCrtDpr = null;
  let uCrtReduced = null;

  const disposeGlResources = () => {
    ready = false;
    if (!gl || contextLost) {
      vao = null;
      vbo = null;
      persistProg = null;
      crtProg = null;
      srcTex = null;
      pingTex = [null, null];
      pingFbo = [null, null];
      return;
    }
    try {
      if (srcTex) gl.deleteTexture(srcTex);
      for (let i = 0; i < 2; i += 1) {
        if (pingTex[i]) gl.deleteTexture(pingTex[i]);
        if (pingFbo[i]) gl.deleteFramebuffer(pingFbo[i]);
      }
      if (vbo) gl.deleteBuffer(vbo);
      if (vao) gl.deleteVertexArray(vao);
      if (persistProg) gl.deleteProgram(persistProg);
      if (crtProg) gl.deleteProgram(crtProg);
    } catch (_) {
      // Ignore deletion errors during teardown
    }
    vao = null;
    vbo = null;
    persistProg = null;
    crtProg = null;
    srcTex = null;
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
      const status = gl.checkFramebufferStatus(gl.FRAMEBUFFER);
      if (status !== gl.FRAMEBUFFER_COMPLETE) {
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
      uCrtTexel = gl.getUniformLocation(crtProg, 'uTexelSize');
      uCrtAccent = gl.getUniformLocation(crtProg, 'uAccent');
      uCrtCursor = gl.getUniformLocation(crtProg, 'uCursor');
      uCrtDpr = gl.getUniformLocation(crtProg, 'uDpr');
      uCrtReduced = gl.getUniformLocation(crtProg, 'uReducedMotion');

      vao = gl.createVertexArray();
      vbo = gl.createBuffer();
      if (!vao || !vbo) {
        disposeGlResources();
        return false;
      }
      gl.bindVertexArray(vao);
      gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
      gl.bufferData(
        gl.ARRAY_BUFFER,
        new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]),
        gl.STATIC_DRAW,
      );
      gl.enableVertexAttribArray(0);
      gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
      gl.bindVertexArray(null);

      srcTex = createConfiguredTexture(gl, 0, 0);
      if (!srcTex) {
        disposeGlResources();
        return false;
      }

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

      // Upload live 2D canvas into source texture (flip Y so UV (0,0) is bottom-left)
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, srcTex);
      gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, true);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, sourceCanvas);
      gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false);

      // Compute subtle phosphor persistence (disabled under reduced motion or idle/static frames)
      const safeDt = Number.isFinite(dt) ? dt : 0;
      const persist = (!reducedMotion && hasPrevFrame && safeDt > 0.001 && safeDt <= 0.08)
        ? clamp(Math.exp(-safeDt * 68.0), 0.0, 0.30)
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

      // Pass 2: Full CRT optical composite to screen
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.clearColor(0, 0, 0, 0);
      gl.clear(gl.COLOR_BUFFER_BIT);
      gl.useProgram(crtProg);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, pingTex[pingIdx]);
      gl.uniform1i(uCrtFrame, 0);
      gl.uniform2f(uCrtTexel, 1 / pxW, 1 / pxH);
      gl.uniform3f(uCrtAccent, accentRgb[0], accentRgb[1], accentRgb[2]);
      gl.uniform2f(uCrtCursor, cursorNx, cursorNy);
      gl.uniform1f(uCrtDpr, curDpr);
      gl.uniform1f(uCrtReduced, reducedMotion ? 1.0 : 0.0);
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
