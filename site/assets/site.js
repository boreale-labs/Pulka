// Pulka's website (site/README.md): a game's way on the home page, and the
// simulator's size on its buttons. What the apps' sites share (the
// documentation's search, screenshots and copy buttons, the changelog) is
// boreale-site's product.js; the header, its chrome.js; the language, lang.js.
'use strict';

(function () {
  // A game's way (site.css's .way): where there is room, one console whose
  // screen is the chosen step's, each step's name a button. Nothing moves by
  // itself.
  const way = document.querySelector('.way');
  if (way) {
    const wide = matchMedia('(min-width: 47.5em)');
    const steps = [...way.children];
    const names = steps.map((step) => step.querySelector('h3').textContent);
    const buttons = [];
    const choose = (at) => steps.forEach((step, i) => {
      step.classList.toggle('on', i === at);
      buttons[i]?.setAttribute('aria-pressed', String(i === at));
    });
    const lay = () => {
      way.classList.toggle('live', wide.matches);
      steps.forEach((step, i) => {
        const title = step.querySelector('h3');
        if (!wide.matches) { title.textContent = names[i]; return; }
        const button = document.createElement('button');
        button.type = 'button';
        button.textContent = names[i];
        button.addEventListener('click', () => choose(i));
        buttons[i] = button;
        title.replaceChildren(button);
      });
      choose(Math.max(0, steps.findIndex((step) => step.classList.contains('on'))));
    };
    wide.addEventListener('change', lay);
    lay();
  }

  // What the simulator downloads, on its buttons: "· 4 MB" in the page's
  // language (build_site.py's simulator_size()).
  for (const size of document.querySelectorAll('.size[data-bytes]')) {
    try {
      const mb = Math.max(1, Math.round(Number(size.dataset.bytes) / 1e6));
      size.textContent = `· ${new Intl.NumberFormat(document.documentElement.lang, { style: 'unit', unit: 'megabyte' }).format(mb)}`;
    } catch { /* no size then */ }
  }
})();
