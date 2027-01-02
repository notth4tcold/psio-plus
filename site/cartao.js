// Página Cartão: instala o menu e cuida das capas, direto no cartão SD aberto pelo navegador.
// O pacote da pasta CAPAS é o mesmo do capas.py, byte a byte; quem mudar um muda o outro.
const $ = id => document.getElementById(id);
const LARG = 80, ALT = 84, SETOR = 2352;
const SLOT = 7 * 2048, POR_ARQUIVO = 17, MAXIMO = 62 * POR_ARQUIVO;
const CAPAS_URL = 'https://raw.githubusercontent.com/xlenore/psx-covers/main/covers/default/';
const ANTIGO = 'MENU-ANTIGO.SYS'; // dentro de CAPAS, para não sujar a raiz

let raiz, jogos = [], versoes = {}, trabalhando = false;
const mudou = () => jogos.some(j => j.nova || j.lista);

function dizer(onde, texto, tipo) {
  $(onde).textContent = texto;
  $(onde).className = 'diz ' + (tipo || '');
}
const diz = (texto, tipo) => dizer('diz', texto, tipo);

/* Arquivos */

const extensao = n => (n.match(/\.[^.]*$/) || [''])[0].toLowerCase();
const e_jogo = n => ['.bin', '.iso', '.img'].includes(extensao(n));
const oculto = n => n[0] === '.' || /^system volume information$/i.test(n) || /^found\./i.test(n) || n.toUpperCase() === 'CAPAS';
// a mesma ordem do capas.py
const compara = (a, b) => { a = a.toLowerCase(); b = b.toLowerCase(); return a < b ? -1 : a > b ? 1 : 0; };

async function listar(pasta) {
  const r = [];
  for await (const e of pasta.values()) r.push(e);
  return r.sort((a, b) => compara(a.name, b.name));
}

const bytes = async (arquivo, de = 0, ate = arquivo.size) => new Uint8Array(await arquivo.slice(de, ate).arrayBuffer());

async function gravar(pasta, nome, dados) {
  $('ejete').hidden = false; // "Pronto" aqui não garante que o sistema já terminou de escrever
  const a = await (await pasta.getFileHandle(nome, { create: true })).createWritable();
  try { await a.write(dados); } catch (e) { await a.abort().catch(() => {}); throw e; }
  await a.close();
}

const achar = async (pasta, nome) => (await listar(pasta)).find(e => e.kind === 'file' && e.name.toUpperCase() === nome.toUpperCase());

/* Código do jogo: o nome do programa em SYSTEM.CNF, no começo da imagem */

async function codigo(arquivo) {
  const sinc = await bytes(arquivo, 0, 16);
  const cru = sinc.length === 16 && sinc[0] === 0 && sinc[11] === 0 && sinc.subarray(1, 11).every(b => b === 255);
  const passo = cru ? SETOR : 2048, pula = cru ? (sinc[15] === 2 ? 24 : 16) : 0;
  const ler = async (lba, tam) => {
    const r = new Uint8Array(Math.ceil(tam / 2048) * 2048);
    for (let i = 0; i * 2048 < tam; i++) r.set(await bytes(arquivo, (lba + i) * passo + pula, (lba + i) * passo + pula + 2048), i * 2048);
    return r.subarray(0, tam);
  };
  const letras = new TextDecoder('latin1');
  const volume = await ler(16, 2048);
  if (letras.decode(volume.subarray(1, 6)) !== 'CD001') return '';
  const num = (d, i) => new DataView(d.buffer, d.byteOffset).getUint32(i, true);
  const pasta = await ler(num(volume, 158), Math.min(num(volume, 166), 65536));
  for (let i = 0; i < pasta.length;) {
    const n = pasta[i];
    if (!n) { i = (Math.floor(i / 2048) + 1) * 2048; continue; }
    const nome = letras.decode(pasta.subarray(i + 33, i + 33 + pasta[i + 32]));
    if (/^SYSTEM\.CNF/i.test(nome)) {
      const cnf = letras.decode(await ler(num(pasta, i + 2), Math.min(num(pasta, i + 10), 2048)));
      const m = cnf.match(/BOOT\s*=\s*cdrom:?\\*(?:.*\\)?([A-Z]{2,4})[_-]?(\d{3})\.?(\d{2})/i);
      return m ? (m[1] + '-' + m[2] + m[3]).toUpperCase() : '';
    }
    i += n;
  }
  return '';
}

const REGIAO = { A: 'América', U: 'América', E: 'Europa', P: 'Japão' };
const regiao = c => /^(SL|SC|PA|PC|ES)/.test(c) ? REGIAO[c[2]] || '' : '';

/* Capas */

// Aceita o mesmo que o menu lê: 24 bits, sem compressão, até 128x128. Devolve os pontos de cima para baixo, em RGBA.
function bmp_ler(d) {
  const v = new DataView(d.buffer, d.byteOffset, d.length);
  if (d.length < 54 || d[0] !== 66 || d[1] !== 77 || d[28] !== 24 || d[30]) throw new Error('não é BMP de 24 bits');
  const ini = v.getUint32(10, true), w = v.getInt32(18, true), h = v.getInt32(22, true), passo = w * 3 + 3 & ~3;
  if (!(w > 0 && w <= 128 && h > 0 && h <= 128) || ini + passo * h > d.length) throw new Error('tamanho não aceito');
  const p = new Uint8ClampedArray(w * h * 4);
  for (let y = 0, o = 0; y < h; y++)
    for (let x = 0, i = ini + (h - 1 - y) * passo; x < w; x++, i += 3, o += 4) {
      p[o] = d[i + 2]; p[o + 1] = d[i + 1]; p[o + 2] = d[i]; p[o + 3] = 255;
    }
  return { w, h, p };
}

function bmp_fazer(p) {
  const tam = LARG * 3 * ALT, d = new Uint8Array(54 + tam), v = new DataView(d.buffer);
  d[0] = 66; d[1] = 77;
  v.setUint32(2, d.length, true); v.setUint32(10, 54, true); v.setUint32(14, 40, true);
  v.setInt32(18, LARG, true); v.setInt32(22, ALT, true); v.setUint16(26, 1, true); v.setUint16(28, 24, true); v.setUint32(34, tam, true);
  for (let y = 0, o = 0; y < ALT; y++)
    for (let x = 0, i = 54 + (ALT - 1 - y) * LARG * 3; x < LARG; x++, i += 3, o += 4) {
      d[i] = p[o + 2]; d[i + 1] = p[o + 1]; d[i + 2] = p[o];
    }
  return d;
}

// Qualquer imagem vira 80x84. Reduz pela metade várias vezes: direto, o navegador deixa a capa serrilhada.
async function converter(blob) {
  let img = await createImageBitmap(blob), w = img.width, h = img.height;
  for (;;) {
    const fim = w <= LARG * 2 && h <= ALT * 2;
    w = fim ? LARG : Math.max(LARG, w >> 1);
    h = fim ? ALT : Math.max(ALT, h >> 1);
    const t = new OffscreenCanvas(w, h), c = t.getContext('2d');
    c.fillStyle = '#000';
    c.fillRect(0, 0, w, h);
    c.imageSmoothingQuality = 'high';
    c.drawImage(img, 0, 0, w, h);
    if (fim) return bmp_fazer(c.getImageData(0, 0, w, h).data);
    img = t;
  }
}

/* Pacote da pasta CAPAS */

// Igual a nome_soma() de main.c.
function soma(nome) {
  let h = 2166136261;
  for (const c of nome.replace(/[A-Z]/g, m => m.toLowerCase()).replace(/[^a-z0-9]/g, ''))
    h = Math.imul(h ^ c.charCodeAt(0), 16777619) >>> 0;
  return h;
}

function slot(nome, bmp) {
  const { w, h, p } = bmp_ler(bmp);
  if (w > LARG || h > ALT) throw new Error('maior que 80x84');
  const lw = w + 1 & ~1, d = new Uint8Array(SLOT), v = new DataView(d.buffer);
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++) {
      const o = (y * w + x) * 4;
      v.setUint16((y * lw + x) * 2, 0x8000 | p[o + 2] >> 3 << 10 | p[o + 1] >> 3 << 5 | p[o] >> 3, true);
    }
  const e = LARG * ALT * 2;
  d.set([67, 65, 80, 65], e); // "CAPA"
  v.setUint32(e + 4, soma(nome), true);
  d[e + 8] = w;
  d[e + 9] = h;
  return d;
}

async function pacote(andou) {
  const vezes = new Map(), somas = [], slots = [];
  for (const j of jogos.todas) vezes.set(soma(j), (vezes.get(soma(j)) || 0) + 1);
  for (const [i, j] of jogos.entries()) {
    andou(i / jogos.length);
    if (!j.capa || new TextEncoder().encode(j.nome).length > 62 || vezes.get(soma(j.nome)) > 1) continue; // o menu lê estas da pasta
    const f = await j.capa.getFile();
    if (f.size > 1 << 20) continue;
    let s;
    try { s = slot(j.nome, await bytes(f)); } catch { continue; }
    slots.push(s);
    somas.push(soma(j.nome));
    if (slots.length === MAXIMO) break;
  }
  const nome = n => 'CAPAS' + String(n).padStart(2, '0') + '.DAT';
  const tirar = async (pasta, n) => { const a = await achar(pasta, n); if (a) await pasta.removeEntry(a.name); };
  const pasta = (await listar(raiz)).find(e => e.kind === 'directory' && e.name.toUpperCase() === 'CAPAS') || await raiz.getDirectoryHandle('CAPAS', { create: true });
  // o índice sai primeiro e volta por último: interrompido, o menu usa as capas das pastas
  await tirar(pasta, nome(0));
  let n = 0;
  for (let i = 0; i < slots.length; i += POR_ARQUIVO) await gravar(pasta, nome(++n), new Blob(slots.slice(i, i + POR_ARQUIVO)));
  if (slots.length) {
    const d = new Uint8Array(12 + somas.length * 4), v = new DataView(d.buffer);
    d.set(new TextEncoder().encode('PSIOCAPA'));
    v.setUint32(8, somas.length, true);
    somas.forEach((s, i) => v.setUint32(12 + i * 4, s, true));
    await gravar(pasta, nome(0), d);
  }
  for (const e of await listar(pasta)) {
    const m = e.name.match(/^CAPAS(\d\d)\.DAT$/i);
    if (m && +m[1] > n) await pasta.removeEntry(e.name);
  }
  return slots.length;
}

/* Jogos */

async function examinar(pasta) {
  const arqs = (await listar(pasta)).filter(e => e.kind === 'file' && e.name[0] !== '.');
  const imagens = arqs.filter(e => e_jogo(e.name));
  if (!imagens.length) return null;
  const j = { pasta, nome: pasta.name, codigo: '', capa: arqs.find(e => extensao(e.name) === '.bmp'), notas: [] };
  for (const i of imagens.slice(0, 3)) {
    try { j.codigo = await codigo(await i.getFile()); } catch { /* imagem cortada: fica sem código */ }
    if (j.codigo) break;
  }
  if (j.capa) {
    try { j.pontos = bmp_ler(await bytes(await j.capa.getFile())); } catch { j.notas.push('A capa não serve para o PSIO. Troque por outra.'); }
  }
  if (new TextEncoder().encode(j.nome).length > 62) j.notas.push('Nome da pasta longo demais: a capa demora mais a abrir.');
  const faixas = imagens.filter(e => /\(track \d+\)/i.test(e.name));
  if (faixas.length > 1 && !arqs.some(e => extensao(e.name) === '.cu2')) j.notas.push('Jogo em várias faixas (Track). O PSIO pede um BIN só, com arquivo CU2.');
  const discos = imagens.filter(e => /\b(dis[ck]|cd)\s*\d/i.test(e.name) && !/\(track (?!0*1\))\d+\)/i.test(e.name));
  if (discos.length > 1 && discos.length <= 6 && !faixas.length && !arqs.some(e => /^multidisc\.lst$/i.test(e.name))) j.discos = discos.map(e => e.name);
  return j;
}

function desenhar(j) {
  const li = j.li || (j.li = document.createElement('li'));
  const tela = document.createElement('canvas'), nome = document.createElement('b'), pe = document.createElement('small'), acoes = document.createElement('div');
  tela.width = LARG; tela.height = ALT;
  const ver = j.nova ? bmp_ler(j.nova) : j.pontos;
  if (ver) {
    tela.width = ver.w; tela.height = ver.h;
    tela.getContext('2d').putImageData(new ImageData(ver.p, ver.w, ver.h), 0, 0);
  }
  tela.setAttribute('role', 'img');
  tela.setAttribute('aria-label', ver ? T('Capa') : T('Sem capa'));
  nome.textContent = j.nome;
  pe.textContent = [j.codigo || T('Sem código'), T(regiao(j.codigo)), j.nova ? T('capa nova, falta salvar') : ver ? '' : T('sem capa')].filter(Boolean).join(' · ');
  const avisos = j.notas.map(n => Object.assign(document.createElement('small'), { className: 'nota', textContent: T(n) }));
  const botao = (texto, fazer) => Object.assign(document.createElement('button'), { type: 'button', className: 'segundo', textContent: T(texto), onclick: fazer });
  acoes.className = 'acoes';
  if (j.codigo) acoes.append(botao('Baixar', () => ocupado(async () => {
    diz(T('Baixando a capa de {0}...', j.nome));
    const r = await baixar(j);
    diz(r === 'ok' ? T('Capa baixada. Falta salvar no cartão.') : r === 'falta' ? T('Não há capa para {0} na coleção. Escolha uma imagem sua.', j.codigo) : T('Não consegui baixar. Veja a internet e tente de novo.'), r === 'ok' ? '' : 'ruim');
  })));
  acoes.append(botao('Escolher', () => {
    const e = Object.assign(document.createElement('input'), { type: 'file', accept: 'image/*' });
    e.onchange = () => e.files[0] && usar(j, e.files[0]);
    e.click();
  }));
  const extra = j.discos ? [Object.assign(document.createElement('small'), { className: 'nota', textContent: j.lista ? T('Lista de discos pronta, falta salvar.') : T('{0} discos, sem a lista que permite trocar.', j.discos.length) })] : [];
  if (j.discos && !j.lista) extra.push(botao('Criar lista de discos', () => { j.lista = true; desenhar(j); contar(); }));
  li.className = j.nova || j.lista ? 'novo' : '';
  li.replaceChildren(tela, nome, pe, ...avisos, ...extra, acoes);
  li.ondragover = e => { e.preventDefault(); li.classList.add('solta'); };
  li.ondragleave = () => li.classList.remove('solta');
  li.ondrop = e => { e.preventDefault(); li.classList.remove('solta'); if (e.dataTransfer.files[0]) usar(j, e.dataTransfer.files[0]); };
}

function filtrar() {
  const t = $('busca').value.trim().toLowerCase(), f = $('filtro').value;
  for (const j of jogos)
    j.li.hidden = !(j.nome.toLowerCase().includes(t) || j.codigo.toLowerCase().includes(t)) ||
      f === 'sem' && !!(j.pontos || j.nova) || f === 'nota' && !(j.notas.length || j.discos);
}

function contar() {
  const faltam = jogos.filter(j => !j.pontos && !j.nova).length;
  $('baixar').disabled = trabalhando || !jogos.some(j => !j.pontos && !j.nova && j.codigo);
  $('salvar').disabled = trabalhando || !jogos.length;
  return T('Jogos: {0}.', jogos.length) + ' ' + (faltam ? T('Sem capa: {0}.', faltam) : T('Todos com capa.'));
}

async function usar(j, arquivo) {
  if (trabalhando) return;
  try { j.nova = await converter(arquivo); } catch { return diz(T('Não consegui abrir essa imagem. Use PNG, JPG ou WebP.'), 'ruim'); }
  desenhar(j);
  contar();
  diz(T('Capa de {0} trocada. Falta salvar no cartão.', j.nome));
}

async function baixar(j) {
  try {
    const r = await fetch(CAPAS_URL + j.codigo + '.jpg');
    if (r.status === 404) return 'falta';
    if (!r.ok) return 'erro';
    j.nova = await converter(await r.blob());
  } catch { return 'erro'; }
  desenhar(j);
  return 'ok';
}

async function ocupado(fazer) {
  if (trabalhando) return;
  trabalhando = true;
  for (const b of document.querySelectorAll('button')) b.disabled = true;
  try { await fazer(); } catch (e) {
    console.error(e);
    diz(e && e.name === 'NotAllowedError' ? T('O navegador não deixou gravar no cartão. Clique de novo e permita.')
      : e && e.name === 'QuotaExceededError' ? T('Falta espaço no cartão.')
      : T('Algo deu errado. Veja se o cartão continua ligado e se não está protegido contra gravação, e abra-o de novo.'), 'ruim');
  } finally {
    trabalhando = false;
    $('barra').hidden = true;
    for (const b of document.querySelectorAll('button')) b.disabled = false;
    contar();
  }
}

function andamento(v) {
  $('barra').hidden = false;
  $('barra').value = v;
}

// Vários de uma vez, sem afogar o cartão nem o site.
async function cada(lista, quantos, fazer) {
  let i = 0, feitos = 0;
  await Promise.all(Array.from({ length: quantos }, async () => {
    while (i < lista.length) {
      await fazer(lista[i++]);
      andamento(++feitos / lista.length);
    }
  }));
}

/* Menu */

// A versão escrita no programa, ou '' se é outro menu.
function menu_versao(d) {
  const partes = [];
  for (let s = 16; (s + 1) * SETOR <= d.length; s++) partes.push(d.subarray(s * SETOR + 24, s * SETOR + 24 + 2048));
  const texto = new TextDecoder('latin1');
  return (partes.map(p => texto.decode(p)).join('').match(/version (1\.0\.\d+)/) || [])[1] || '';
}

// Setores 0 a 15: a área de licença, que sai do menu que a pessoa já tem.
const licenca_boa = d => d.length === 16 * SETOR && /^\s*Licensed\s+by/.test(new TextDecoder('latin1').decode(d.subarray(4 * SETOR + 24, 4 * SETOR + 46)));

async function menu_ver() {
  const a = await achar(raiz, 'MENU.SYS'), capas = (await listar(raiz)).find(e => e.kind === 'directory' && e.name.toUpperCase() === 'CAPAS');
  const f = await a.getFile(), v = f.size < 8 << 20 ? menu_versao(await bytes(f)) : ''; // o original tem 83 MB
  const numero = x => +x.split('.')[2], novo = !!v && numero(versoes.menu) > numero(v);
  $('menu-novo').hidden = !novo;
  $('menu-voltar').hidden = !(capas && v && await achar(capas, ANTIGO));
  $('menu-estado').textContent = !v ? T('O cartão está com outro menu. O Psio Plus {0} entra no lugar dele, e o antigo fica guardado no cartão.', versoes.menu)
    : v === versoes.menu ? T('O cartão já está com o Psio Plus {0}, a versão desta página.', v)
    : novo ? T('O Psio Plus {0} já pode ser instalado. O seu cartão está com o {1}. Jogos, capas e opções não mudam.', versoes.menu, v)
    : T('O cartão está com o Psio Plus {0}. Esta página tem o {1}.', v, versoes.menu);
  $('menu-instalar').textContent = !v ? T('Instalar o Psio Plus {0}', versoes.menu) : v === versoes.menu ? T('Instalar de novo') : novo ? T('Atualizar para o {0}', versoes.menu) : T('Trocar pelo {0}', versoes.menu);
  return { a, f, v, capas };
}

$('menu-instalar').onclick = () => ocupado(async () => {
  const { a, f, v, capas } = await menu_ver(), licenca = await bytes(f, 0, 16 * SETOR);
  if (!licenca_boa(licenca)) return dizer('diz-menu', T('O MENU.SYS deste cartão não parece um menu do PSIO. Nada foi mudado.'), 'ruim');
  dizer('diz-menu', T('Baixando o menu...'));
  let novo;
  try {
    const r = await fetch('menu.bin', { cache: 'no-cache' });
    novo = new Uint8Array(await r.arrayBuffer());
    if (!r.ok || !novo.length || novo.length % SETOR) throw 0;
  } catch { return dizer('diz-menu', T('Não consegui baixar o menu. Nada foi mudado.'), 'ruim'); }
  const tudo = new Uint8Array(licenca.length + novo.length);
  tudo.set(licenca);
  tudo.set(novo, licenca.length);
  if (menu_versao(tudo) !== versoes.menu) return dizer('diz-menu', T('O menu baixado não é o esperado. Nada foi mudado.'), 'ruim');
  if (!v) {
    dizer('diz-menu', T('Guardando o menu antigo. Pode demorar um pouco...'));
    const pasta = capas || await raiz.getDirectoryHandle('CAPAS', { create: true }), velho = await achar(pasta, ANTIGO);
    await gravar(pasta, velho ? velho.name : ANTIGO, f);
    if ((await (await achar(pasta, ANTIGO)).getFile()).size !== f.size) throw new Error('cópia');
  }
  dizer('diz-menu', T('Gravando o menu...'));
  await gravar(raiz, a.name, tudo);
  const lido = await bytes(await (await achar(raiz, 'MENU.SYS')).getFile());
  if (lido.length !== tudo.length || !lido.every((b, i) => b === tudo[i])) return dizer('diz-menu', T('O menu gravado não confere. Instale de novo antes de usar o cartão.'), 'ruim');
  await menu_ver();
  dizer('diz-menu', T('Pronto: Psio Plus {0} no cartão. Ejete antes de tirar.', versoes.menu), 'bom');
});

$('menu-voltar').onclick = () => ocupado(async () => {
  const { a, capas } = await menu_ver(), velho = await (await achar(capas, ANTIGO)).getFile();
  if (!licenca_boa(await bytes(velho, 0, 16 * SETOR))) return dizer('diz-menu', T('O menu guardado não está inteiro. Nada foi mudado.'), 'ruim');
  dizer('diz-menu', T('Devolvendo o menu antigo. Pode demorar um pouco...'));
  await gravar(raiz, a.name, velho);
  await menu_ver();
  dizer('diz-menu', T('Pronto: o menu antigo voltou. Ejete antes de tirar.'), 'bom');
});

// Ejetado, o cartão some daqui: a faixa amarela já cumpriu o papel dela.
setInterval(async () => {
  if (!raiz || trabalhando || $('ejete').hidden) return;
  try { await raiz.getFileHandle('MENU.SYS'); } catch (e) {
    if (e.name !== 'NotFoundError' || trabalhando) return;
    raiz = null;
    $('ejete').hidden = $('aberto').hidden = true;
    dizer('diz-abrir', T('O cartão saiu. Para mexer nele de novo, abra-o outra vez.'), 'bom');
  }
}, 2000);

/* Botões */

$('abrir').onclick = () => ocupado(async () => {
  let pasta;
  try { pasta = await showDirectoryPicker({ id: 'psio', mode: 'readwrite' }); } catch {
    return dizer('diz-abrir', T('Nenhum cartão aberto.') + ($('linux').hidden ? '' : ' ' + T('Se o Chrome recusou a pasta ("contains system files"), veja a explicação abaixo.')), 'ruim');
  }
  if (!await achar(pasta, 'MENU.SYS')) return dizer('diz-abrir', T('Não achei o MENU.SYS aí. Escolha o cartão inteiro, não uma pasta de dentro dele. Num cartão novo, copie antes o MENU.SYS do seu PSIO.'), 'ruim');
  raiz = pasta;
  dizer('diz-abrir', T('Lendo os jogos...'));
  versoes = await (await fetch('versoes.json', { cache: 'no-cache' })).json();
  const pastas = (await listar(raiz)).filter(e => e.kind === 'directory' && !oculto(e.name)), achados = [];
  $('aberto').hidden = false;
  await menu_ver();
  await cada(pastas, 4, async p => {
    try { const j = await examinar(p); if (j) achados.push(j); } catch { /* pasta que não abre */ }
    dizer('diz-abrir', T('Lendo os jogos...') + ' ' + achados.length);
  });
  jogos = achados.sort((a, b) => compara(a.nome, b.nome));
  jogos.todas = pastas.map(p => p.name);
  jogos.forEach(desenhar);
  $('jogos').replaceChildren(...jogos.map(j => j.li));
  filtrar();
  dizer('diz-abrir', T('Cartão aberto.'), 'bom');
  diz(contar());
});

$('baixar').onclick = () => ocupado(async () => {
  const lista = jogos.filter(j => !j.pontos && !j.nova && j.codigo), conta = { ok: 0, falta: 0, erro: 0 };
  diz(T('Baixando capas: {0}...', lista.length));
  await cada(lista, 4, async j => { conta[await baixar(j)]++; });
  filtrar();
  diz([T('Capas baixadas: {0}.', conta.ok), conta.falta && T('Sem capa na coleção: {0}. Para essas, escolha uma imagem sua.', conta.falta),
    conta.erro && T('Não baixaram: {0}. Tente de novo.', conta.erro), conta.ok && T('Falta salvar no cartão.')].filter(Boolean).join(' '), conta.erro ? 'ruim' : '');
});

$('salvar').onclick = () => ocupado(async () => {
  diz(T('Salvando... não tire o cartão.'));
  for (const j of jogos) {
    if (j.nova) {
      const nome = j.capa ? j.capa.name : 'cover.bmp';
      await gravar(j.pasta, nome, j.nova);
      j.capa = await j.pasta.getFileHandle(nome);
      j.pontos = bmp_ler(j.nova);
      j.notas = j.notas.filter(n => !n.startsWith('A capa'));
      j.nova = null;
    }
    if (j.lista) {
      await gravar(j.pasta, 'MULTIDISC.LST', j.discos.join('\r\n') + '\r\n');
      j.lista = j.discos = null;
    }
    desenhar(j);
  }
  await pacote(andamento);
  const n = jogos.filter(j => j.pontos).length; // conta também as que o menu lê da pasta do jogo
  filtrar();
  diz(T('Pronto. Capas no cartão: {0}. Ejete antes de tirar.', n), 'bom');
});

$('busca').oninput = $('filtro').onchange = filtrar;
window.onbeforeunload = e => { if (trabalhando || mudou()) e.preventDefault(); };
$('navegador').hidden = !!window.showDirectoryPicker;
$('comeco').hidden = !window.showDirectoryPicker;
$('linux').hidden = !/Linux/.test(navigator.userAgent) || /Android/.test(navigator.userAgent);
