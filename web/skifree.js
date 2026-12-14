/*
 * SkiFree WebAssembly Frontend
 * Loads skifree.wasm (compiled from decompiled ski32.exe C11 source),
 * drives the 40ms (25 FPS) game tick loop, renders the RGBA framebuffer,
 * synthesizes retro Web Audio SFX, and manages persistent High Scores.
 */

(() => {
  "use strict";

  const TICK_MS = 40; // Exact ski32.exe SetTimer interval (40ms = 25 Hz)
  const COURSE_NAMES = ["Free Ski", "Slalom", "Freestyle", "Tree Slalom"];
  const COURSE_KEYS = ["SS", "FS", "GS"];
  const COURSE_LABELS = ["Slalom (500m)", "Freestyle (1000m)", "Tree Slalom (1000m)"];
  const STORAGE_KEY = "skifree_wasm_highscores_v1";

  const canvas = document.getElementById("ski-canvas");
  const ctx = canvas.getContext("2d", { alpha: false });
  const stage = document.getElementById("stage");

  const elTitle = document.getElementById("window-title");
  const elCoursePill = document.getElementById("course-pill");
  const elTime = document.getElementById("st-time");
  const elDist = document.getElementById("st-dist");
  const elSpeed = document.getElementById("st-speed");
  const elStyle = document.getElementById("st-style");
  const elBanner = document.getElementById("overlay-banner");

  const btnNew = document.getElementById("btn-new");
  const btnPause = document.getElementById("btn-pause");
  const btnFast = document.getElementById("btn-fast");
  const btnSound = document.getElementById("btn-sound");
  const btnScores = document.getElementById("btn-scores");
  const btnHelp = document.getElementById("btn-help");

  const modalScores = document.getElementById("modal-scores");
  const elScoresText = document.getElementById("scores-text");
  const modalHelp = document.getElementById("modal-help");

  let wasm = null;
  let imgData = null;
  let soundEnabled = true;
  let audioCtx = null;
  let lastTickAt = 0;
  let activeScoreTab = 0;
  let lastHighlight = null; // { courseId, idx, missedValue, isTime }

  /* =========================================================================
   * Retro Web Audio Synthesizer for ski32.exe's 9 sound events
   * ========================================================================= */
  function ensureAudio() {
    if (!soundEnabled) return null;
    if (!audioCtx) {
      const AC = window.AudioContext || window.webkitAudioContext;
      if (AC) audioCtx = new AC();
    }
    if (audioCtx && audioCtx.state === "suspended") {
      audioCtx.resume().catch(() => {});
    }
    return audioCtx;
  }

  function playTone(freqStart, freqEnd, duration, type = "square", gainPeak = 0.08) {
    const ac = ensureAudio();
    if (!ac) return;
    const now = ac.currentTime;
    const osc = ac.createOscillator();
    const gain = ac.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(freqStart, now);
    if (freqEnd !== freqStart) {
      osc.frequency.exponentialRampToValueAtTime(Math.max(20, freqEnd), now + duration);
    }
    gain.gain.setValueAtTime(gainPeak, now);
    gain.gain.exponentialRampToValueAtTime(0.001, now + duration);
    osc.connect(gain);
    gain.connect(ac.destination);
    osc.start(now);
    osc.stop(now + duration);
  }

  function playNoise(duration, gainPeak = 0.1) {
    const ac = ensureAudio();
    if (!ac) return;
    const bufSize = Math.floor(ac.sampleRate * duration);
    const buf = ac.createBuffer(1, bufSize, ac.sampleRate);
    const ch = buf.getChannelData(0);
    for (let i = 0; i < bufSize; i++) ch[i] = Math.random() * 2 - 1;
    const src = ac.createBufferSource();
    src.buffer = buf;
    const gain = ac.createGain();
    gain.gain.setValueAtTime(gainPeak, ac.currentTime);
    gain.gain.exponentialRampToValueAtTime(0.001, ac.currentTime + duration);
    src.connect(gain);
    gain.connect(ac.destination);
    src.start();
  }

  let lastRoarMs = 0;
  function playSound(id) {
    if (!soundEnabled) return;
    switch (id) {
      case 1: /* Crash */
        playNoise(0.16, 0.11);
        playTone(160, 55, 0.18, "sawtooth", 0.08);
        break;
      case 2: /* Jump */
        playTone(260, 620, 0.13, "triangle", 0.08);
        break;
      case 3: /* Dog yelp */
        playTone(720, 460, 0.09, "square", 0.06);
        break;
      case 4: /* Land */
        playNoise(0.05, 0.04);
        break;
      case 5: /* Snowboarder jump */
        playTone(340, 580, 0.1, "triangle", 0.05);
        break;
      case 6: /* Novice hit */
        playTone(220, 110, 0.14, "sawtooth", 0.07);
        break;
      case 7: /* Yeti eat! */
        playTone(150, 70, 0.25, "sawtooth", 0.12);
        setTimeout(() => playTone(200, 90, 0.22, "square", 0.1), 180);
        break;
      case 8: /* Dog pee */
        playNoise(0.08, 0.03);
        break;
      case 9: /* Yeti roar (rate-limited) */ {
        const now = performance.now();
        if (now - lastRoarMs > 850) {
          lastRoarMs = now;
          playTone(130, 85, 0.24, "sawtooth", 0.07);
        }
        break;
      }
    }
  }

  /* =========================================================================
   * High Scores (exact ski32.exe sub_402ec0 top-10 logic, stored in localStorage)
   * ========================================================================= */
  function loadHighScores() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      if (raw) {
        const parsed = JSON.parse(raw);
        if (parsed && Array.isArray(parsed.SS) && Array.isArray(parsed.FS) && Array.isArray(parsed.GS)) {
          return parsed;
        }
      }
    } catch (_) {}
    return { SS: [], FS: [], GS: [] };
  }

  function saveHighScores(scores) {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(scores));
    } catch (_) {}
  }

  function formatTime(ms) {
    const safe = Math.max(0, ms | 0);
    const cs = Math.floor((safe % 1000) / 10);
    const totalSec = Math.floor(safe / 1000);
    const sec = totalSec % 60;
    const totalMin = Math.floor(totalSec / 60);
    const min = totalMin % 60;
    const hr = Math.floor(totalMin / 60);
    const p2 = (n) => String(n).padStart(2, "0");
    return `${String(hr).padStart(2, " ")}:${p2(min)}:${p2(sec)}.${p2(cs)}`;
  }

  function recordCourseFinish(courseId, value, isTime) {
    const key = COURSE_KEYS[courseId] || "SS";
    const scores = loadHighScores();
    // Matches ski32.exe: times are stored negated so higher is better
    const storedVal = isTime ? -value : value;
    const list = scores[key].slice(0, 10);
    let insertIdx = 0;
    while (insertIdx < list.length && storedVal <= list[insertIdx]) {
      insertIdx++;
    }
    if (insertIdx < 10) {
      list.splice(insertIdx, 0, storedVal);
      if (list.length > 10) list.length = 10;
      scores[key] = list;
      saveHighScores(scores);
    }
    lastHighlight = {
      courseId,
      idx: insertIdx,
      value,
      isTime: !!isTime,
    };
    openScoresModal(courseId);
  }

  function renderScoresTab(courseId) {
    activeScoreTab = courseId;
    document.querySelectorAll(".score-tab").forEach((b) => {
      b.classList.toggle("active", Number(b.dataset.course) === courseId);
    });
    const key = COURSE_KEYS[courseId];
    const isTime = courseId !== 1;
    const list = loadHighScores()[key];
    const lines = [`${COURSE_LABELS[courseId]}`, "--------------------------------"];
    if (list.length === 0) {
      lines.push("No scores recorded yet.");
      lines.push("Ski through the START flags!");
    } else {
      list.forEach((v, i) => {
        const display = isTime ? formatTime(-v) : String(v).padStart(9, " ");
        let suffix = "";
        if (lastHighlight && lastHighlight.courseId === courseId && lastHighlight.idx === i) {
          suffix = " <-- that's you!";
        }
        lines.push(`${String(i + 1).padStart(2, " ")}. ${display}${suffix}`);
      });
    }
    if (lastHighlight && lastHighlight.courseId === courseId && lastHighlight.idx >= 10) {
      lines.push("");
      const display = lastHighlight.isTime
        ? formatTime(lastHighlight.value)
        : String(lastHighlight.value).padStart(9, " ");
      lines.push(`    ${display} <-- try again!`);
    }
    elScoresText.textContent = lines.join("\n");
  }

  function openScoresModal(courseId = 0) {
    if (wasm && !wasm.ski_is_paused()) {
      wasm.ski_toggle_pause();
      syncUi();
    }
    renderScoresTab(courseId);
    modalScores.classList.add("open");
  }

  function closeScoresModal() {
    modalScores.classList.remove("open");
    lastHighlight = null;
    if (wasm && wasm.ski_is_paused()) {
      wasm.ski_toggle_pause();
      syncUi();
    }
  }

  /* =========================================================================
   * Canvas Sizing & Frame Rendering
   * ========================================================================= */
  function resizeCanvas() {
    if (!wasm) return;
    const rect = stage.getBoundingClientRect();
    const w = Math.max(320, Math.min(1280, Math.floor(rect.width)));
    const h = Math.max(300, Math.min(960, Math.floor(rect.height)));
    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
      wasm.ski_resize(w, h);
      imgData = null;
    }
    renderFrame();
  }

  function renderFrame() {
    if (!wasm) return;
    wasm.ski_render();
    const w = wasm.ski_get_width();
    const h = wasm.ski_get_height();
    const ptr = wasm.ski_get_framebuffer();
    const view = new Uint8ClampedArray(wasm.memory.buffer, ptr, w * h * 4);
    if (!imgData || imgData.width !== w || imgData.height !== h) {
      imgData = new ImageData(w, h);
    }
    imgData.data.set(view);
    ctx.putImageData(imgData, 0, 0);
  }

  function syncUi() {
    if (!wasm) return;
    const paused = wasm.ski_is_paused();
    const fast = wasm.ski_is_fast_mode();
    const alive = wasm.ski_is_alive();
    const mode = wasm.ski_get_course_mode();

    elTime.textContent = formatTime(wasm.ski_get_time_ms());
    elDist.textContent = `${String(wasm.ski_get_dist_m()).padStart(5, " ")}m`;
    elSpeed.textContent = `${String(wasm.ski_get_speed_ms()).padStart(5, " ")}m/s`;
    elStyle.textContent = String(wasm.ski_get_style()).padStart(7, " ");

    elCoursePill.textContent = COURSE_NAMES[mode] || "Free Ski";
    elTitle.textContent = paused
      ? "Ski Paused ... Press F3 to continue"
      : "SkiFree";

    btnPause.classList.toggle("active", !!paused);
    btnPause.textContent = paused ? "Resume (F3)" : "Pause (F3)";
    btnFast.classList.toggle("fast-on", !!fast);
    btnFast.textContent = fast ? "Fast Mode (F): ON" : "Fast Mode (F): OFF";

    if (paused && !modalScores.classList.contains("open") && !modalHelp.classList.contains("open")) {
      elBanner.textContent = "Ski Paused ... Press F3 to continue";
      elBanner.classList.add("visible");
    } else if (!alive) {
      elBanner.textContent = "Eaten by the Abominable Snow Monster! Click or press Enter / F2 to play again.";
      elBanner.classList.add("visible");
    } else {
      elBanner.classList.remove("visible");
    }
  }

  /* =========================================================================
   * Input Mapping (Mouse, Touch, Keyboard -> ski32.exe VK / Char events)
   * ========================================================================= */
  function canvasCoords(clientX, clientY) {
    const r = canvas.getBoundingClientRect();
    return [
      Math.floor(((clientX - r.left) / r.width) * canvas.width),
      Math.floor(((clientY - r.top) / r.height) * canvas.height),
    ];
  }

  canvas.addEventListener("mousemove", (e) => {
    if (!wasm) return;
    const [x, y] = canvasCoords(e.clientX, e.clientY);
    wasm.ski_on_mousemove(x, y);
  });

  canvas.addEventListener("mousedown", (e) => {
    if (!wasm || e.button !== 0) return;
    ensureAudio();
    wasm.ski_on_mouseclick();
    renderFrame();
    syncUi();
  });

  // Touch support: drag to steer, quick tap to jump/trick
  let touchStartTime = 0;
  let touchMoved = false;
  canvas.addEventListener("touchstart", (e) => {
    if (!wasm || e.touches.length === 0) return;
    e.preventDefault();
    ensureAudio();
    touchStartTime = performance.now();
    touchMoved = false;
    const t = e.touches[0];
    const [x, y] = canvasCoords(t.clientX, t.clientY);
    wasm.ski_on_mousemove(x, y);
  }, { passive: false });

  canvas.addEventListener("touchmove", (e) => {
    if (!wasm || e.touches.length === 0) return;
    e.preventDefault();
    touchMoved = true;
    const t = e.touches[0];
    const [x, y] = canvasCoords(t.clientX, t.clientY);
    wasm.ski_on_mousemove(x, y);
  }, { passive: false });

  canvas.addEventListener("touchend", (e) => {
    if (!wasm) return;
    e.preventDefault();
    if (!touchMoved || performance.now() - touchStartTime < 200) {
      wasm.ski_on_mouseclick();
      renderFrame();
      syncUi();
    }
  }, { passive: false });

  const CODE_TO_VK = {
    ArrowLeft: 0x25,
    KeyA: 0x25,
    ArrowUp: 0x26,
    KeyW: 0x26,
    ArrowRight: 0x27,
    KeyD: 0x27,
    ArrowDown: 0x28,
    KeyS: 0x28,
    Space: 0x20,
    Enter: 0x0d,
    Home: 0x24,
    PageUp: 0x21,
    End: 0x23,
    PageDown: 0x22,
    Insert: 0x2d,
    Numpad0: 0x60,
    Numpad1: 0x61,
    Numpad2: 0x62,
    Numpad3: 0x63,
    Numpad4: 0x64,
    Numpad6: 0x66,
    Numpad7: 0x67,
    Numpad8: 0x68,
    Numpad9: 0x69,
    F2: 0x71,
    F3: 0x72,
    KeyP: 0x72,
  };

  window.addEventListener("keydown", (e) => {
    if (!wasm) return;

    if (modalScores.classList.contains("open")) {
      if (e.key === "Escape" || e.key === "Enter") {
        e.preventDefault();
        closeScoresModal();
      }
      return;
    }
    if (modalHelp.classList.contains("open")) {
      if (e.key === "Escape" || e.key === "Enter") {
        e.preventDefault();
        modalHelp.classList.remove("open");
      }
      return;
    }

    ensureAudio();

    const vk = CODE_TO_VK[e.code];
    if (vk !== undefined) {
      e.preventDefault();
      wasm.ski_on_keydown(vk);
      renderFrame();
      syncUi();
      return;
    }

    if (e.key.length === 1 && !e.ctrlKey && !e.metaKey && !e.altKey) {
      const ch = e.key.charCodeAt(0);
      if ("fFtxXyY".includes(e.key)) {
        e.preventDefault();
        wasm.ski_on_char(ch);
        renderFrame();
        syncUi();
      }
    }
  });

  /* Toolbar Buttons */
  btnNew.addEventListener("click", () => {
    if (!wasm) return;
    ensureAudio();
    wasm.ski_reset(Date.now() >>> 0);
    renderFrame();
    syncUi();
    canvas.focus();
  });

  btnPause.addEventListener("click", () => {
    if (!wasm) return;
    wasm.ski_toggle_pause();
    syncUi();
  });

  btnFast.addEventListener("click", () => {
    if (!wasm) return;
    wasm.ski_toggle_fast();
    syncUi();
  });

  btnSound.addEventListener("click", () => {
    soundEnabled = !soundEnabled;
    btnSound.textContent = soundEnabled ? "Sound: ON" : "Sound: OFF";
    btnSound.classList.toggle("active", !soundEnabled);
    if (soundEnabled) ensureAudio();
  });

  btnScores.addEventListener("click", () => openScoresModal(activeScoreTab));
  document.getElementById("btn-scores-ok").addEventListener("click", closeScoresModal);
  document.getElementById("btn-scores-clear").addEventListener("click", () => {
    saveHighScores({ SS: [], FS: [], GS: [] });
    lastHighlight = null;
    renderScoresTab(activeScoreTab);
  });
  document.querySelectorAll(".score-tab").forEach((b) => {
    b.addEventListener("click", () => renderScoresTab(Number(b.dataset.course)));
  });

  btnHelp.addEventListener("click", () => {
    modalHelp.classList.add("open");
  });
  document.getElementById("btn-help-ok").addEventListener("click", () => {
    modalHelp.classList.remove("open");
  });

  window.addEventListener("resize", resizeCanvas);

  /* =========================================================================
   * Game Loop & WASM Boot
   * ========================================================================= */
  function frameLoop(ts) {
    if (wasm) {
      if (lastTickAt === 0) lastTickAt = ts;
      const elapsed = ts - lastTickAt;
      if (elapsed >= TICK_MS) {
        // Clamp catch-up to avoid spiral after tab switch
        const steps = Math.min(3, Math.floor(elapsed / TICK_MS));
        for (let i = 0; i < steps; i++) {
          lastTickAt += TICK_MS;
          wasm.ski_tick(Math.floor(lastTickAt) >>> 0);
        }
        renderFrame();
        syncUi();
      }
    }
    requestAnimationFrame(frameLoop);
  }

  async function boot() {
    const imports = {
      env: {
        js_play_sound: playSound,
        js_on_course_finish: recordCourseFinish,
      },
    };

    let result;
    try {
      if (WebAssembly.instantiateStreaming) {
        result = await WebAssembly.instantiateStreaming(fetch("skifree.wasm"), imports);
      } else {
        throw new Error("no streaming");
      }
    } catch (_) {
      const resp = await fetch("skifree.wasm");
      const bytes = await resp.arrayBuffer();
      result = await WebAssembly.instantiate(bytes, imports);
    }

    wasm = result.instance.exports;

    const rect = stage.getBoundingClientRect();
    const w = Math.max(320, Math.min(1280, Math.floor(rect.width || 640)));
    const h = Math.max(300, Math.min(960, Math.floor(rect.height || 480)));
    canvas.width = w;
    canvas.height = h;
    wasm.ski_init(w, h, Date.now() >>> 0);

    renderFrame();
    syncUi();
    requestAnimationFrame(frameLoop);
  }

  boot().catch((err) => {
    elBanner.textContent = `Failed to load skifree.wasm: ${err.message}. Serve web/ over HTTP.`;
    elBanner.classList.add("visible");
    console.error(err);
  });
})();
