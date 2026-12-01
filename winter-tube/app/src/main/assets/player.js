(() => {
  if (!['m.youtube.com', 'www.youtube.com', 'youtube.com'].includes(location.hostname)) return;
  if (window.__winterTubePlayer) return;
  function videoId() {
    const u = new URL(location.href);
    const id = u.pathname === '/watch' ? u.searchParams.get('v') :
      (u.pathname.match(/^\/(?:shorts|live|embed)\/([\w-]{11})(?:\/|$)/) || [])[1];
    return /^[\w-]{11}$/.test(id || '') ? id : '';
  }
  let rate = 0;
  let previous = new WeakMap();
  function applyRate(v) {
    if (!(v instanceof HTMLVideoElement) || v.closest('.ad-showing, .ad-interrupting')) return;
    if (rate) {
      if (!previous.has(v)) previous.set(v, v.playbackRate || 1);
      if (v.playbackRate !== rate) v.playbackRate = rate;
    } else if (previous.has(v)) {
      v.playbackRate = previous.get(v);
      previous.delete(v);
    }
  }
  function speed(value) {
    if (![0, .75, 1, 1.25, 1.5, 1.75, 2].includes(value)) return;
    rate = value;
    document.querySelectorAll('video').forEach(applyRate);
  }
  document.addEventListener('loadedmetadata', e => applyRate(e.target), true);
  document.addEventListener('playing', e => applyRate(e.target), true);
  const state = {ended: '', videoId, speed};
  let port;
  window.addEventListener('message', event => {
    if (event.data !== 'wintertube-player-v1' || !event.ports[0] || port) return;
    port = event.ports[0];
    port.postMessage('ready');
  });
  document.addEventListener('ended', event => {
    const v = event.target;
    if (v instanceof HTMLVideoElement && v.ended &&
        !v.closest('.ad-showing, .ad-interrupting')) {
      state.ended = videoId();
      if (port && state.ended) port.postMessage(state.ended);
    }
  }, true);
  window.__winterTubePlayer = state;
})();
