// Worker : charge sa propre instance WebAssembly et execute les cribles hors du thread UI.
importScripts('sieve.js');
let fns = null;
async function init() {
  if (fns) return;
  const m = await createSieve();
  fns = {
    eratosthene: m.cwrap('sieve_eratosthene', 'number', ['number']),
    wheel30:     m.cwrap('sieve_wheel30',     'number', ['number']),
    sundaram:    m.cwrap('sieve_sundaram',    'number', ['number']),
    segment:     m.cwrap('count_range',       'number', ['number', 'number']),
  };
}
self.onmessage = async (e) => {
  const d = e.data;
  try {
    await init();
    if (d.warm) return self.postMessage({ warm: true });
    const t = performance.now();
    const count = d.algo === 'segment' ? fns.segment(d.lo, d.hi) : fns[d.algo](d.n);
    self.postMessage({ count, ms: performance.now() - t, id: d.id });
  } catch (err) {
    self.postMessage({ error: String(err), id: d.id });
  }
};
