// Brings the game's data and saves into place, then starts it. Texts: T below.
(() => {
  let said = null; try { said = localStorage.getItem('rusty-lang'); } catch {}      // in a frame on somebody's page (itch.io) the browser may refuse it
  const pl = (said || navigator.language || 'en').startsWith('pl');
  const phone = matchMedia('(pointer: coarse)').matches && navigator.maxTouchPoints > 0;
  const T = pl ? {
    size: m => `Dane gry: ${m} MB, wczytywane raz. Potem przeglądarka trzyma je u siebie.`, go: 'GRAJ', load: 'Wczytywanie', start: 'Zapalanie świec…',
    touch: 'Przyciski pojawią się na ekranie. Najwygodniej w poziomie. Pad też działa.', keys: 'Klawiatura (ENTER: wybierz, BACKSPACE: wstecz) albo pad. Klawisze zmienisz w OPCJE > STEROWANIE. Zapisy zostają w tej przeglądarce.',
    back: '« Strona projektu', bad: 'Nie udało się wczytać gry', again: 'SPRÓBUJ PONOWNIE', old: 'Ta przeglądarka jest za stara na grę (brakuje WebAssembly albo DecompressionStream). Zaktualizuj ją albo pobierz wersję na komputer.', end: 'Do zobaczenia!', full: 'PEŁNY EKRAN', file: 'Gra działa tylko z serwera WWW, nie z pliku na dysku.'
  } : {
    size: m => `Game data: ${m} MB, fetched once. Your browser keeps them afterwards.`, go: 'PLAY', load: 'Loading', start: 'Lighting the candles…',
    touch: 'The buttons appear on the screen. Best held sideways. A gamepad works too.', keys: 'Keyboard (ENTER: select, BACKSPACE: back) or gamepad. Change the keys in OPTIONS > CONTROLS. Saves stay in this browser.',
    back: '« Project page', bad: 'The game could not be loaded', again: 'TRY AGAIN', old: 'This browser is too old for the game (WebAssembly or DecompressionStream is missing). Please update it, or download the version for your computer.', end: 'See you!', full: 'FULL SCREEN', file: 'The game runs only from a web server, not from a file on the disk.'
  };
  const $ = id => document.getElementById(id), say = $('say'), go = $('go'), bar = $('bar');
  document.documentElement.lang = pl ? 'pl' : 'en';
  $('hint').textContent = phone ? T.touch : T.keys; $('back').textContent = T.back; go.textContent = T.go; $('full').title = T.full; $('full').setAttribute('aria-label', T.full);
  const stop = t => { say.innerHTML = ''; say.append(Object.assign(document.createElement('p'), { textContent: t })); };
  if (location.protocol === 'file:') { stop(T.file); go.hidden = true; return; }
  if (!window.WebAssembly || !window.DecompressionStream) { stop(T.old); go.hidden = true; return; }

  let index = null;
  const plan = fetch('dane.json', { cache: 'no-cache' }).then(r => { if (!r.ok) throw Error('dane.json ' + r.status); return r.json(); })
    .then(j => { index = j; stop(T.size(Math.round(j.parts.reduce((a, p) => a + p.n, 0) / 1e6))); });
  plan.catch(e => stop(`${T.bad}: ${e.message}`));

  const FULL = document.documentElement;
  const full = () => { const f = FULL.requestFullscreen || FULL.webkitRequestFullscreen; if (f) Promise.resolve(f.call(FULL)).then(() => { navigator.keyboard?.lock?.().catch(() => {}); return screen.orientation?.lock?.('landscape'); }).catch(() => {}); };
  if (!FULL.requestFullscreen && !FULL.webkitRequestFullscreen) $('full').hidden = true;
  else if (phone) document.addEventListener('fullscreenchange', () => { $('full').hidden = !!document.fullscreenElement; });   // there the game's own buttons need the corner
  $('full').onclick = () => { document.fullscreenElement ? document.exitFullscreen() : full(); $('canvas').focus(); };

  async function part(p, seen) {
    for (let turn = 0; ; ++turn) {
      let got = 0, late; const halt = new AbortController(), wake = () => { clearTimeout(late); late = setTimeout(() => halt.abort(), 15000); };   // a line gone dead: ask again
      try {
        wake();
        const r = await fetch('dane/' + p.f, { signal: halt.signal });
        if (!r.ok) throw Error(p.f + ' ' + r.status);
        const count = new TransformStream({ transform(c, out) { wake(); got += c.length; seen(c.length); out.enqueue(c); } });
        return new Uint8Array(await new Response(r.body.pipeThrough(count).pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
      } catch (e) { seen(-got); if (turn >= 5) throw e; await new Promise(k => setTimeout(k, 500 << turn)); }
      finally { clearTimeout(late); }
    }
  }
  const script = src => new Promise((ok, no) => { const s = document.createElement('script'); s.src = src; s.onload = ok; s.onerror = () => no(Error(src)); document.body.append(s); });

  async function start() {
    go.hidden = true; bar.hidden = false;
    if (phone) full();
    try {
      await plan;
      const all = index.parts.reduce((a, p) => a + p.n, 0); let have = 0;
      const seen = n => { have += n; const c = Math.min(100, Math.floor(have * 100 / all)); bar.firstChild.style.width = c + '%'; bar.firstChild.style.setProperty('--p', c); stop(`${T.load} ${c}%`); };
      const ready = new Promise((ok, no) => {
        window.Module = { canvas: $('canvas'), print: t => console.log(t), printErr: t => console.warn(t), locateFile: f => f + '?' + index.code,
          onRuntimeInitialized: ok, onAbort: w => no(Error(String(w))) };
      });
      await script('rusty.js?' + index.code); await ready;
      const FS = Module.FS;
      FS.mkdir('/save'); FS.mount(Module.IDBFS, { autoPersist: true }, '/save');
      await new Promise(ok => FS.syncfs(true, e => { if (e) console.warn('saves', e); ok(); }));
      const dirs = new Set(['']);
      const dir = d => { if (dirs.has(d)) return; dir(d.slice(0, Math.max(0, d.lastIndexOf('/')))); FS.mkdir('/' + d); dirs.add(d); };
      const queue = index.parts.slice();
      await Promise.all([0, 1, 2, 3].map(async () => {
        for (let p; (p = queue.shift());) {
          const raw = await part(p, seen); let at = 0;
          for (const [f, n] of p.files) { dir(f.slice(0, f.lastIndexOf('/'))); FS.writeFile('/' + f, raw.subarray(at, at + n)); at += n; }
        }
      }));
      // the long CD songs: an empty file until the game wants one; the four played last stay in memory, the browser keeps the rest
      const lately = [], coming = new Set(), never = new Set();
      dir('assets/cd_audio');
      for (const s in index.songs) FS.writeFile('/' + s, new Uint8Array());
      window.rustySong = path => {
        path = path.replace(/^\//, '');
        if (!(path in index.songs)) return 1;
        const at = lately.indexOf(path);
        if (at >= 0) { lately.push(lately.splice(at, 1)[0]); return 1; }
        if (never.has(path)) return -1;
        if (!coming.has(path)) {
          coming.add(path);
          (async () => {
            for (let turn = 0; ; ++turn) try {
              const r = await fetch('dane/' + index.songs[path], { signal: AbortSignal.timeout(90000) });
              if (!r.ok) throw Error(path + ' ' + r.status);
              FS.writeFile('/' + path, new Uint8Array(await r.arrayBuffer())); lately.push(path);
              if (lately.length > 4) FS.writeFile('/' + lately.shift(), new Uint8Array());
              break;
            } catch (e) { console.warn('song', e); if (turn >= 2) { never.add(path); setTimeout(() => never.delete(path), 60000); break; } }
            coming.delete(path);
          })();
        }
        return 0;
      };
      stop(T.start);
      navigator.storage?.persist?.();
      await new Promise(k => setTimeout(k, 60));
      document.body.classList.add('play'); $('canvas').focus();
      try { Module.callMain([]); } catch (e) { if (e !== 'unwind') throw e; }
    } catch (e) {
      console.error(e); document.body.classList.remove('play'); stop(`${T.bad}: ${e.message || e}`); bar.hidden = true;
      go.textContent = T.again; go.hidden = false; go.onclick = () => location.reload();
    }
  }
  go.onclick = start;
  window.rustyEnd = () => { document.body.classList.remove('play'); bar.hidden = true; stop(T.end); go.textContent = T.go; go.hidden = false; go.onclick = () => location.reload(); };
  addEventListener('contextmenu', e => e.target.id === 'canvas' && e.preventDefault());
  addEventListener('beforeunload', () => { try { Module.FS.syncfs(false, () => {}); } catch {} });
})();
