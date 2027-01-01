// What is Pulka's own in its web simulator (web/app.js): boreale-kit's
// web/simulator.js, sim_logic.js and sw.js read it. Loaded by the page and by
// the service worker: nothing runs here but the definitions.
'use strict';

(function (root) {
  // The tour (tour=1): Home, the Library, the demo server's Catalogue, a game
  // installed on the way, the Downloads, the Preferences; and the same by the
  // sidebar's tabs, for the look that has one.
  const TOUR = 'w10.say:play.w40.down.w30.say:library.r.w40.say:catalogue.r.w50.say:page.right.a.w50.say:download.a.w20.say:sled.b.w10.r.w60' +
               '.say:preferences.plus.w10.down*3.a.w45.say:end.w60';
  const TOUR_SIDEBAR = 'w10.say:home.w40.left.down.say:library.w30.down.say:catalogue.w50.right.down*2.say:game.w20.a.w30.say:download.a.w40' +
               '.b.left.down.say:downloads.right.w60.left.down*2.say:preferences.w45.say:end.w60';

  // The big package two servers give at once (servers=together): fetched for that setting alone.
  const TOGETHER_FILE = '/app/samples/demo/files/together.nsp';
  function preloadTogether(m, sim) {
    m.addRunDependency('together');
    fetch(`together.nsp${sim.version ? `?v=${sim.version}` : ''}`)
      .then((res) => { if (!res.ok) throw new Error(`together.nsp: ${res.status}`); return res.arrayBuffer(); })
      .then((bytes) => m.FS.writeFile(TOGETHER_FILE, new Uint8Array(bytes)))
      .catch((e) => sim.log(String(e), true))
      .finally(() => m.removeRunDependency('together'));
  }

  const SimApp = {
    name: 'Pulka',
    id: 'pulka',                   // pulka.js, its ccalls, PULKA_SIM_*, <body data-pulka>
    storage: 'pulka',              // what the page keeps in localStorage (web/theme.js reads it too)
    repo: 'boreale-labs/Pulka',
    siteSource: 'pulka',           // utm_source of the links to Boréale's sites
    data: '/pulka_data',           // util/paths.cpp's data folder
    keptPerDeployment: true,
    configSchema: 1,               // config::SCHEMA (source/util/config.hpp)
    config: {},
    lookAskWith: 'no_demo',
    buildFiles: ['together.nsp'],
    // Reports open an issue on GitHub: none until Pulka has a release and its
    // issues, so the button says "soon", like the site's footer.
    reports: false,
    tourSteps: (sim) => (sim.startValues.get('look') === 'boreale' ? TOUR_SIDEBAR : TOUR),
    page: {
      // The demo server's packages (signed with the host tests' key) install
      // as a console's would, unless the URL says signed=0.
      env(env, sim) {
        const on = (v) => v != null && !['', '0', 'false', 'off', 'no'].includes(String(v).toLowerCase());
        if (!on(sim.current.get('no_demo')) && !sim.current.has('signed')) env.PULKA_SIM_SIGNED = '1';
      },
      preRun(m, sim) {
        if (sim.current.get('servers') === 'together') preloadTogether(m, sim);
      },
    },
  };
  if (typeof module === 'object' && module.exports) module.exports = SimApp;
  else root.SimApp = SimApp;
})(typeof self !== 'undefined' ? self : this);
