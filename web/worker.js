// Worker : charge sa propre instance WebAssembly et execute les calculs hors du thread UI.
importScripts('sieve.js');
let M = null, fns = null, curN = 0;
async function init() {
  if (fns) return;
  M = await createSieve();
  const c = (n, a) => M.cwrap(n, 'number', a);
  fns = {
    eratosthene: c('sieve_eratosthene', ['number']),
    wheel30:     c('sieve_wheel30', ['number']),
    sundaram:    c('sieve_sundaram', ['number']),
    segment:     c('count_range', ['number', 'number']),
    somme:       c('somme_range', ['number', 'number']),
    sortPrep:    c('sort_prepare', ['number', 'number']),
    sortExec:    c('sort_exec', ['number']),
    sortCheck:   c('sort_check', []),
    sortPtr:     c('sort_ptr', []),
    sortFree:    c('sort_free', []),
    memPrep:     c('mem_prepare', ['number']),
    memChase:    c('mem_chase', ['number']),
    memScan:     c('mem_scan', ['number']),
    memFree:     c('mem_free', []),
  };
}
function merge2(a, b) {
  const out = new Float64Array(a.length + b.length);
  let i = 0, j = 0, k = 0;
  while (i < a.length && j < b.length) out[k++] = a[i] <= b[j] ? a[i++] : b[j++];
  while (i < a.length) out[k++] = a[i++];
  while (j < b.length) out[k++] = b[j++];
  return out;
}
// Calibre le nombre d'iterations pour que la mesure dure >= 30 ms
function timed(fn, start) {
  let n = start;
  for (;;) {
    const t = performance.now(); fn(n); const ms = performance.now() - t;
    if (ms >= 30 || n >= 4e8) return { n, ms };
    n = Math.min(4e8, Math.ceil(n * Math.max(2, 40 / Math.max(ms, 0.05))));
  }
}
self.onmessage = async (e) => {
  const d = e.data;
  try {
    if (d.algo === 'merge2') {                      // fusion de deux tranches triées (fusion parallèle)
      const a = new Float64Array(d.a), b = new Float64Array(d.b);
      const t = performance.now(), r = merge2(a, b);
      return self.postMessage({ buf: r.buffer, ms: performance.now() - t, id: d.id }, [r.buffer]);
    }
    if (d.algo === 'merge') {                       // fusion de tableaux tries (arbre de fusions pairwise)
      let arrs = d.bufs.map(b => new Float64Array(b));
      const t = performance.now();
      while (arrs.length > 1) {
        const nx = [];
        for (let i = 0; i < arrs.length; i += 2) nx.push(i + 1 < arrs.length ? merge2(arrs[i], arrs[i + 1]) : arrs[i]);
        arrs = nx;
      }
      const ms = performance.now() - t, r = arrs[0];
      let ok = 1; for (let i = 1; i < r.length; i++) if (r[i - 1] > r[i]) { ok = 0; break; }
      return self.postMessage({ ms, count: ok, n: r.length });
    }
    await init();
    if (d.warm) return self.postMessage({ warm: true });
    if (d.algo === 'sortprep') { curN = fns.sortPrep(d.lo, d.hi); return self.postMessage({ count: curN }); }
    if (d.algo === 'sortexec') {
      const t = performance.now(); fns.sortExec(d.mode); const ms = performance.now() - t;
      const ok = fns.sortCheck();
      let buf = null;
      if (d.send) buf = new Float64Array(M.HEAPF64.buffer, fns.sortPtr(), curN).slice().buffer;
      fns.sortFree();
      return self.postMessage({ count: ok, ms, buf }, buf ? [buf] : []);
    }
    if (d.algo === 'mem') {
      if (fns.memPrep(d.bytes) < 0) throw new Error('mémoire insuffisante');
      fns.memChase(1e5);                                  // chauffe
      const lat = timed(fns.memChase, 1e6);
      const sc = timed(fns.memScan, 1);
      fns.memFree();
      return self.postMessage({ ns: lat.ms * 1e6 / lat.n, bw: d.bytes * sc.n / (sc.ms / 1000) / 1e9 });
    }
    const t = performance.now();
    const count = (d.algo === 'segment' || d.algo === 'somme') ? fns[d.algo](d.lo, d.hi) : fns[d.algo](d.n);
    self.postMessage({ count, ms: performance.now() - t, id: d.id });
  } catch (err) {
    self.postMessage({ error: String(err), id: d.id });
  }
};
