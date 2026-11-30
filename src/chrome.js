// window.chrome the way Chrome has it on an ordinary web page: chrome.app, chrome.csi() and chrome.loadTimes().
// Qt WebEngine's is an empty object, and bot walls read that as a bot. Nothing here reaches orca; it only answers
// with timings the page could already read from performance.
(() => {
  const chrome = window.chrome || {};
  if (chrome.loadTimes) return;
  const nav = () => performance.getEntriesByType('navigation')[0] || {};
  const origin = performance.timeOrigin;
  const secs = ms => (origin + (ms || 0)) / 1000;
  const native = (name, fn) => {
    Object.defineProperty(fn, 'name', { value: name });
    Object.defineProperty(fn, 'toString', { value: () => `function ${name}() { [native code] }` });
    return fn;
  };
  const app = {
    isInstalled: false,
    InstallState: { DISABLED: 'disabled', INSTALLED: 'installed', NOT_INSTALLED: 'not_installed' },
    RunningState: { CANNOT_RUN: 'cannot_run', READY_TO_RUN: 'ready_to_run', RUNNING: 'running' },
    getDetails: native('getDetails', () => null),
    getIsInstalled: native('getIsInstalled', () => false),
    runningState: native('runningState', () => 'cannot_run'),
  };
  const csi = native('csi', () => {
    const n = nav();
    return { startE: Math.round(origin), onloadT: Math.round(origin + (n.loadEventEnd || 0)),
             pageT: performance.now(), tran: 15 };
  });
  const loadTimes = native('loadTimes', () => {
    const n = nav();
    const proto = n.nextHopProtocol || 'http/1.1';
    const paint = (performance.getEntriesByName('first-paint')[0] || {}).startTime;
    return {
      requestTime: secs(n.requestStart), startLoadTime: secs(n.startTime), commitLoadTime: secs(n.responseStart),
      finishDocumentLoadTime: secs(n.domContentLoadedEventEnd), finishLoadTime: secs(n.loadEventEnd),
      firstPaintTime: secs(paint), firstPaintAfterLoadTime: 0, navigationType: 'Other',
      wasFetchedViaSpdy: proto === 'h2' || proto === 'h3', wasNpnNegotiated: proto !== 'http/1.1',
      npnNegotiatedProtocol: proto === 'http/1.1' ? 'unknown' : proto,
      wasAlternateProtocolAvailable: false, connectionInfo: proto,
    };
  });
  for (const [k, v] of Object.entries({ app, csi, loadTimes }))
    if (!(k in chrome)) chrome[k] = v;
  if (!window.chrome)
    Object.defineProperty(window, 'chrome', { value: chrome, writable: true, enumerable: true, configurable: true });
})();
