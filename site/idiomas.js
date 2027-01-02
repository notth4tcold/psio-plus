// Idiomas do site. O texto em português, como está na página, é a chave; idiomas.txt traz o resto.
const IDIOMAS = { pt: 'Português', en: 'English', es: 'Español', ja: '日本語' };
const idioma = (() => {
  let quer = '';
  try { quer = localStorage.getItem('idioma') || ''; } catch { /* sem memória: vale o do navegador */ }
  quer = new URLSearchParams(location.search).get('lang') || quer || navigator.language || '';
  quer = quer.slice(0, 2).toLowerCase();
  return IDIOMAS[quer] ? quer : 'en';
})();
const textos = new Map();
const UNIDADES = 'title,h1,h2,p,li,td,summary,button,option,nav a,.botao,svg text,.creditos span';
const normal = t => t.replace(/\s+/g, ' ').trim();

// Traduz uma frase das mensagens; {0}, {1}... recebem os valores.
function T(texto, ...valores) {
  return (textos.get(texto) || texto).replace(/\{(\d)\}/g, (_, n) => valores[n]);
}

// Os pedaços da página que são uma frase inteira, sem outros dentro.
function unidades() {
  return [...document.querySelectorAll(UNIDADES)].filter(e => !e.querySelector('p,li,h2,button,img,svg,summary'));
}

function traduzir() {
  for (const e of unidades()) {
    const t = textos.get(normal(e.innerHTML));
    if (t) e.innerHTML = t;
  }
  for (const nome of ['alt', 'placeholder', 'aria-label'])
    for (const e of document.querySelectorAll('[' + nome + ']')) e.setAttribute(nome, T(e.getAttribute(nome)));
  for (const e of document.querySelectorAll('img[data-idioma]')) e.src = e.getAttribute('src').replace('img/', 'img/' + idioma + '/');
}

function escolha() {
  const s = document.createElement('select');
  s.id = 'idioma';
  s.setAttribute('aria-label', 'Language');
  for (const [k, nome] of Object.entries(IDIOMAS)) s.add(new Option(nome, k, false, k === idioma));
  s.onchange = () => {
    try { localStorage.setItem('idioma', s.value); } catch { /* vale só para esta visita */ }
    const u = new URL(location);
    u.searchParams.set('lang', s.value);
    location.replace(u);
  };
  document.querySelector('nav div').append(s);
}

document.documentElement.lang = idioma === 'pt' ? 'pt-BR' : idioma;
const idioma_pronto = (async () => {
  const pagina = new Promise(r => document.readyState === 'loading' ? document.addEventListener('DOMContentLoaded', r) : r());
  if (idioma !== 'pt') {
    document.documentElement.classList.add('espera'); // não mostra o português antes da tradução
    try {
      const r = await fetch('idiomas.txt', { cache: 'no-cache' }), n = Object.keys(IDIOMAS).indexOf(idioma);
      if (r.ok) for (const bloco of (await r.text()).split(/\n\n+/)) {
        const l = bloco.split('\n').filter(x => x[0] !== '#');
        if (l.length === 4) textos.set(l[0], l[n]);
      }
    } catch { /* fica em português */ }
    await pagina;
    traduzir();
    document.documentElement.classList.remove('espera');
  } else {
    await pagina;
  }
  escolha();
})();
