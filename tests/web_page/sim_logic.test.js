// Tests for web/app.js and the kit's sim_logic.js, the web simulator's page logic that touches
// neither the page nor Pulka: `node --test tests/web_page/*.test.js`
// (CI's host tests). The page itself runs in CI's headless Chromium
// (the kit's web_smoke.py).
'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const path = require('node:path');
const fs = require('node:fs');

const L = require('../../library/boreale-kit/web/sim_logic.js')(require('../../web/app.js'));
Object.assign(L, require('../../web/app.js').logic);

const manifest = JSON.parse(fs.readFileSync(path.join(__dirname, '../../web/params.json'), 'utf8'));
const known = new Map(manifest.params.map((p) => [p.name, p]));

test('every language has its flag, as on the website', () => {
  assert.deepEqual(Object.keys(L.FLAGS).sort(), L.LANGUAGES.map(([code]) => code).sort());
  assert.equal(L.flag('fr'), '\u{1F1EB}\u{1F1F7}');
  assert.equal(L.flag('es-419'), '\u{1F1F2}\u{1F1FD}');
  assert.equal(L.flag('zh-Hant'), '\u{1F1F9}\u{1F1FC}');
  assert.equal(L.flag('xx'), '');
  // The website's (boreale-site's FLAGS, library/boreale-site), the same.
  const site = fs.readFileSync(path.join(__dirname, '../../library/boreale-site/boreale_site/__init__.py'), 'utf8');
  const pairs = /^FLAGS = \{([^}]*)\}/m.exec(site)[1].matchAll(/"([^"]+)": "([A-Z]{2})"/g);
  assert.deepEqual(Object.fromEntries([...pairs].map(([, c, f]) => [c, f])), L.FLAGS);
});

test('a browser language to one of the console\'s', () => {
  assert.equal(L.consoleLanguage('fr-CA'), 'fr-CA');
  assert.equal(L.consoleLanguage('fr-BE'), 'fr');
  assert.equal(L.consoleLanguage('en-GB'), 'en-US');
  assert.equal(L.consoleLanguage('es'), 'es');
  assert.equal(L.consoleLanguage('es-ES'), 'es');
  assert.equal(L.consoleLanguage('es-MX'), 'es-419');
  assert.equal(L.consoleLanguage('pt-BR'), 'pt-BR');
  assert.equal(L.consoleLanguage('pt-PT'), 'pt');
  assert.equal(L.consoleLanguage('zh-TW'), 'zh-Hant');
  assert.equal(L.consoleLanguage('zh-Hant-HK'), 'zh-Hant');
  assert.equal(L.consoleLanguage('zh-CN'), 'zh-Hans');
  assert.equal(L.consoleLanguage('ZH-HANS'), 'zh-Hans');
  assert.equal(L.consoleLanguage('ja-JP'), 'ja');
  assert.equal(L.consoleLanguage('pl'), null);
  assert.equal(L.consoleLanguage(undefined), null);
  assert.equal(L.firstConsoleLanguage(['pl', 'cs', 'de-AT', 'fr']), 'de');
  assert.equal(L.firstConsoleLanguage(['pl']), 'en-US');
  // Every language of the console is one the page offers.
  assert.deepEqual(L.LANGUAGES.map(([code]) => code).sort(), [...known.get('lang').options].sort());
});

test('a flag is off as core/sim_env.h says', () => {
  for (const off of [undefined, null, '', '0', 'false', 'OFF', 'No']) assert.equal(L.isOn(off), false, String(off));
  for (const on of ['1', 'yes', 'true', 'on', 'anything']) assert.equal(L.isOn(on), true, on);
});

test('the URL: only what is set, in the panel\'s order, flags as 1', () => {
  const values = new Map([['zzz', 'x'], ['applet', 'yes'], ['fw', '20.5.0'], ['emummc', '0'], ['now', '']]);
  assert.equal(L.toQuery(values, known), '?fw=20.5.0&applet=1&zzz=x');
  assert.equal(L.toQuery(new Map(), known), '');
  // A visit's UTM tags stay out of the links the page makes.
  assert.equal(L.toQuery(new Map([['fw', '20.5.0'], ['utm_source', 'boreale'], ['utm_medium', 'nav']]), known), '?fw=20.5.0');
  // Read back: names in lower case, the others left out.
  const read = L.readQuery('?APPLET=1&fw=20.5.0&bad-name=1&x%20y=2');
  assert.deepEqual([...read], [['applet', '1'], ['fw', '20.5.0']]);
  // What changed between two sets of settings, as their URLs say.
  const a = new Map([['applet', '1'], ['speed', '300']]);
  const b = new Map([['applet', 'true'], ['speed', '600'], ['battery', '1']]);
  assert.deepEqual(L.changedNames(a, b, known).sort(), ['battery', 'speed']);
});

test('the variables and config.json Pulka starts with', () => {
  const values = new Map([
    ['lang', 'de'], ['theme', 'dark'], ['tab', 'catalogue'], ['rec', 'down'], ['applet', 'yes'],
    ['emummc', '0'], ['fw', '20.5.0'], ['no_demo', '1'], ['keep', '1'], ['unknown_one', 'v'],
  ]);
  const { env, config } = L.startEnvironment(values, known, 'fr', 'light');
  // The page's language and theme, not the URL's: the page already chose.
  // The look the page opens in, where the URL names none.
  assert.deepEqual(config, { language: 'fr', theme: 'light', start_tab: 'catalogue', look_extra: look('horizon') });
  assert.equal(env.PULKA_SIM_APPLET, '1');
  assert.equal(env.PULKA_SIM_EMUMMC, undefined);
  assert.equal(env.PULKA_SIM_FW, '20.5.0');
  assert.equal(env.PULKA_SIM_UNKNOWN_ONE, 'v');   // a newer build's variable still reaches it
  assert.equal(env.PULKA_SIM_NO_DEMO, '1');       // Pulka's own first start (sim/sim_demo.hpp)
  // The page's own: no variable.
  for (const own of ['REC', 'KEEP']) assert.equal(env[`PULKA_SIM_${own}`], undefined, own);
  assert.equal(L.envValue(known.get('applet'), 'off'), '');
  assert.equal(L.envName('dev_builds'), 'PULKA_SIM_DEV_BUILDS');
});

const look = (value) => ({ schema: 1, values: { 'kit/appearance': value } });

test('the look: the URL\'s, else the one kept, else the page\'s', () => {
  const start = (query) => {
    const values = new Map(Object.entries(query));
    return { values, config: L.startEnvironment(values, known, 'en-US', 'dark').config };
  };
  assert.deepEqual(start({ look: 'boreale' }).config.look_extra, look('boreale'));
  const merged = (kept, query) => {
    const { values, config } = start(query);
    return L.mergeConfig(kept, config, values, known);
  };
  const kept = { pin: 'x', look_extra: { schema: 1, values: { 'kit/appearance': 'mosaique', other: 1 } } };
  assert.deepEqual(merged(kept, {}).look_extra, kept.look_extra);
  assert.equal(merged(kept, {}).pin, 'x');
  // Chosen in the URL: over the kept one, its neighbours left alone.
  assert.deepEqual(merged(kept, { look: 'horizon' }).look_extra.values, { 'kit/appearance': 'horizon', other: 1 });
  assert.deepEqual(merged({ pin: 'x' }, {}).look_extra, look('horizon'));
  // A newer schema is left as it is.
  const newer = { look_extra: { schema: 2, values: { a: 1 } } };
  assert.deepEqual(merged(newer, { look: 'horizon' }).look_extra, newer.look_extra);
});

test('a console with nothing on it asks for its look first', () => {
  const asked = (query) => L.startEnvironment(new Map(Object.entries(query)), known, 'en-US', 'dark').config.look_extra.values['kit/look_ask'];
  assert.equal(asked({ no_demo: '1' }), 'first');
  assert.equal(asked({}), undefined);
  assert.equal(asked({ no_demo: '1', look: 'boreale' }), undefined);
  assert.equal(asked({ no_demo: '1', tour: '1' }), undefined);
  assert.equal(asked({ no_demo: '1', rec: 'down' }), undefined);
});

test('steps: read before any is played', () => {
  assert.deepEqual(L.parseSteps('down*3.w15.t640,360.s:skip=3600.say:end.a').map((s) => {
    const { step, ...rest } = s;
    return rest;
  }), [
    { button: 'down', times: 3 }, { wait: 1500 }, { touch: [640, 360] }, { set: ['skip', '3600'] }, { say: 'end' },
    { button: 'a', times: 1 },
  ]);
  assert.deepEqual(L.parseSteps(''), []);
  assert.deepEqual(L.parseSteps('..a..'), [{ button: 'a', times: 1, step: 'a' }]);
  for (const bad of ['jump', 'w', 't1', 's:Bad=1', 'say:', 's:fw=%E0%A4%A']) assert.throws(() => L.parseSteps(`a.${bad}`), /no such step/, bad);
  // A live value with dots and spaces goes through a step and back.
  const step = `s:${L.stepValue('fw', '20.5.0 x')}`;
  assert.ok(!step.slice(2).includes('.'));
  assert.deepEqual(L.parseSteps(step)[0].set, ['fw', '20.5.0 x']);
  assert.deepEqual(L.parseSteps(`s:${L.stepValue('skip', '')}`)[0].set, ['skip', '']);
  // Noted steps written back: a button pressed in a row, once with *N.
  assert.equal(L.stepsText(['down', 'down', 'down', 'w5', 'a', 'a', 's:skip=60', 'say:end']), 'down*3.w5.a*2.s:skip=60.say:end');
  // Every button a step names is one the page presses.
  assert.equal(L.STEP_BUTTONS.length, 14);
});

test('each deployment keeps its data folder in a database of its own', () => {
  assert.equal(L.keptDatabase('/pulka_data', '/Pulka/simulator/'), '/pulka_data@/Pulka/simulator/');
  assert.equal(L.keptDatabase('/pulka_data', '/Pulka/simulator/index.html'), '/pulka_data@/Pulka/simulator/');
  assert.notEqual(L.keptDatabase('/pulka_data', '/Pulka/simulator/v1.2.0/'),
    L.keptDatabase('/pulka_data', '/Pulka/simulator/dev/'));
  assert.notEqual(L.keptDatabase('/pulka_data', '/'), '/pulka_data');
  assert.equal(L.keptDatabase('/pulka_data', ''), '/pulka_data@/');
});

test('what to try first: each with its text in every language, no variable unknown', () => {
  assert.ok(manifest.try.length > 0);
  for (const { id, params } of manifest.try) {
    for (const name of Object.keys(params)) assert.ok(known.has(name) || ['rec', 'tour'].includes(name), `${id}: ${name}`);
    for (const [code] of L.LANGUAGES) {
      const texts = JSON.parse(fs.readFileSync(path.join(__dirname, `../../web/i18n/${code}.json`), 'utf8'));
      assert.ok(texts.ui[`try_${id}`] && texts.ui[`try_${id}_text`], `${code}: try_${id}`);
    }
  }
});
