// Página Psio Plus Link: instala a placa ESP32 e o PSXMemCard Gen2.
const $ = id => document.getElementById(id);
const espera = ms => new Promise(r => setTimeout(r, ms));

function dizer(onde, texto, tipo) {
  $(onde).textContent = texto;
  $(onde).className = 'diz ' + (tipo || '');
}
const diz = (texto, ruim) => dizer('diz', texto, ruim === true ? 'ruim' : ruim);

let versoes = {};
const prontas = fetch('versoes.json').then(r => r.json()).then(v => {
  versoes = v;
  for (const k of ['esp', 'cartao', 'menu']) $('v-' + k).textContent = v[k];
}).catch(() => {});

/* Passo 1: a placa */

const esp_diz = (texto, tipo) => dizer('esp-diz', texto, tipo);
let esp_porta; // guardada entre a pergunta "apagar tudo?" e a resposta

// Reinicia a placa e lê o que ela escreve ao ligar: o nome e a versão do programa.
async function esp_versao(porta) {
  await porta.open({ baudRate: 115200 });
  let texto = '';
  try {
    await porta.setSignals({ dataTerminalReady: false, requestToSend: true });
    await espera(150);
    const l = porta.readable.getReader(), letras = new TextDecoder();
    await porta.setSignals({ dataTerminalReady: false, requestToSend: false });
    const relogio = setTimeout(() => l.cancel().catch(() => {}), 4000);
    try {
      while (!/PS1 Link \d[^\n]*\n/.test(texto)) {
        const { value, done } = await l.read();
        if (done) break;
        texto += letras.decode(value, { stream: true });
      }
    } finally {
      clearTimeout(relogio);
      l.releaseLock();
    }
  } finally { await porta.close(); }
  const nosso = texto.match(/Psio Plus Link (\d[\w.]*)/), outro = texto.match(/PS1 Link (\d[\w.]*)/);
  return nosso ? { nome: 'Psio Plus Link', versao: nosso[1] } : outro ? { nome: 'PS1 Link', versao: outro[1] } : null;
}

async function baixar(nome) {
  const r = await fetch(nome, { cache: 'no-cache' });
  if (!r.ok) throw new Error('baixar');
  return new Uint8Array(await r.arrayBuffer());
}

async function esp_escolher() {
  if (!navigator.serial) { esp_diz(T('Este navegador não fala com a placa. Use o Chrome ou o Edge, num computador.'), 'ruim'); return null; }
  try { return await navigator.serial.requestPort(); } catch { esp_diz(T('Nenhuma porta escolhida. Nada foi gravado.'), 'ruim'); return null; }
}

// zero: apaga tudo e grava as quatro partes. Senão, só o programa: o Wi-Fi e a conta ficam em outra área.
async function esp_gravar(porta, zero) {
  let etapa = 'baixar', transporte, aberta = false;
  const barra = $('esp-barra');
  try {
    esp_diz(T('Baixando o programa...'));
    const { ESPLoader, Transport } = await import('./esptool.js');
    const manifesto = await (await fetch('manifest.json', { cache: 'no-cache' })).json();
    const partes = [];
    for (const p of manifesto.builds[0].parts) partes.push({ path: p.path, address: p.offset, data: await baixar(p.path) });

    etapa = 'ligar';
    esp_diz(T('Conversando com a placa...'));
    transporte = new Transport(porta);
    aberta = true;
    const carga = new ESPLoader({ transport: transporte, baudrate: 460800, romBaudrate: 115200, terminal: { clean() {}, writeLine() {}, write() {} } });
    await carga.main();
    if (carga.chip.CHIP_NAME !== 'ESP32-S3') throw new Error('modelo: ' + T('é um {0}', carga.chip.CHIP_NAME));
    const tamanho = await carga.detectFlashSize();
    if (parseInt(tamanho) < 16 || /KB/.test(tamanho)) throw new Error('modelo: ' + T('a memória dela é de {0}', tamanho));

    if (!zero) { // a divisão da memória tem de ser a mesma; senão, outro programa morou aqui
      const tabela = partes.find(p => p.path === 'partitions.bin'), lida = await carga.readFlash(tabela.address, tabela.data.length);
      if (!tabela.data.every((b, i) => b === lida[i])) throw new Error('outra divisão');
    }
    etapa = 'gravar';
    esp_diz(zero ? T('Apagando e gravando... leva cerca de um minuto. Não tire o cabo.') : T('Atualizando... não tire o cabo.'));
    barra.hidden = false;
    const ordem = partes.filter(p => zero || p.path === 'firmware.bin' || p.path === 'boot_app0.bin');
    const total = ordem.reduce((s, p) => s + p.data.length, 0);
    await carga.writeFlash({
      fileArray: ordem.map(({ data, address }) => ({ data, address })), flashMode: 'keep', flashFreq: 'keep', flashSize: 'keep', eraseAll: zero, compress: true,
      reportProgress: (n, feito) => { barra.value = (ordem.slice(0, n).reduce((s, p) => s + p.data.length, 0) + feito) / total * 100; },
    });
    etapa = 'conferir';
    await carga.after('hard_reset');
    await transporte.disconnect();
    aberta = false;
    esp_diz(T('Gravado. Conferindo...'));
    const v = await esp_versao(porta);
    if (!v || v.versao !== versoes.esp) throw new Error('versao');
    esp_diz(T('Tudo certo: a placa está com o Psio Plus Link {0}.', v.versao) + ' ' + (zero ? T('Siga para o passo 2.') : T('O Wi-Fi e a conta continuam nela.')), 'bom');
  } catch (e) {
    const m = String(e && e.message || e);
    if (aberta) await transporte.disconnect().catch(() => {});
    if (m === 'outra divisão') return esp_perguntar(porta, 'Esta placa foi usada por outro programa e não dá para só atualizar.');
    esp_diz(m.startsWith('modelo') ? T('Esta placa não serve ({0}). É preciso uma ESP32-S3 N16R8. Nada foi gravado.', m.slice(8))
      : etapa === 'baixar' ? T('Não consegui baixar o programa. Nada foi gravado. Veja a internet e tente de novo.')
      : etapa === 'ligar' ? T('A placa não respondeu. Nada foi gravado. Feche outros programas que usem a porta, tire e ponha o cabo e tente de novo. Se continuar, segure o botão BOOT da placa enquanto liga o cabo.')
      : etapa === 'gravar' ? T('A gravação parou no meio. Isso não estraga a placa: tire e ponha o cabo e clique de novo.')
      : T('Foi gravado, mas a placa não disse a versão. Tire e ponha o cabo e clique em Ver a versão da placa.'), 'ruim');
  } finally {
    barra.hidden = true;
    barra.value = 0;
  }
}

function esp_perguntar(porta, motivo) {
  esp_porta = porta;
  esp_diz(T(motivo));
  $('esp-zero').hidden = false;
}

async function esp_ocupado(fazer) {
  const botoes = ['esp-gravar', 'esp-ver', 'esp-limpar', 'esp-sim', 'esp-nao'].map($);
  botoes.forEach(b => b.disabled = true);
  try { await fazer(); } finally { botoes.forEach(b => b.disabled = false); }
}

async function esp_ler(porta) {
  esp_diz(T('Perguntando a versão à placa...'));
  try { return { v: await esp_versao(porta) }; } catch {
    esp_diz(T('Não consegui abrir a porta. Feche outros programas que a usem, tire e ponha o cabo e tente de novo.'), 'ruim');
    return null;
  }
}

$('esp-gravar').onclick = () => esp_ocupado(async () => {
  $('esp-zero').hidden = true;
  const porta = await esp_escolher();
  if (!porta) return;
  await prontas;
  const r = await esp_ler(porta);
  if (!r) return;
  if (r.v) return esp_gravar(porta, false);
  esp_perguntar(porta, 'Não achei o Psio Plus Link nesta placa. Se ela é nova, é assim mesmo.');
});

$('esp-ver').onclick = () => esp_ocupado(async () => {
  $('esp-zero').hidden = true;
  const porta = await esp_escolher();
  if (!porta) return;
  await prontas;
  const r = await esp_ler(porta);
  if (!r) return;
  if (!r.v) return esp_diz(T('Não achei o Psio Plus Link nesta placa. Clique em Instalar ou atualizar.'), 'ruim');
  const nosso = r.v.nome === 'Psio Plus Link', atual = nosso && r.v.versao === versoes.esp;
  esp_diz(atual ? T('A placa está com o Psio Plus Link {0}, a versão desta página. Não precisa atualizar.', r.v.versao)
    : T('Atualização disponível: Psio Plus Link {1}. A placa está com o {0}. Clique em Instalar ou atualizar.', r.v.nome + ' ' + r.v.versao, versoes.esp), atual ? 'bom' : '');
});

$('esp-limpar').onclick = () => esp_ocupado(async () => {
  const porta = await esp_escolher();
  if (porta) esp_perguntar(porta, 'O Wi-Fi e a conta desta placa também serão apagados.');
});
$('esp-nao').onclick = () => { $('esp-zero').hidden = true; esp_diz(T('Cancelado. Nada foi gravado.')); };
$('esp-sim').onclick = () => esp_ocupado(async () => {
  $('esp-zero').hidden = true;
  await prontas;
  await esp_gravar(esp_porta, true);
});

/* Passo 2: o PSXMemCard Gen2 */

const NAO_VIU = 'Não consegui conferir o modo do PSXMemCard Gen2. Não o ponha no PlayStation antes de ver, no menu dele, se o modo está em PS1: em modo PS2 ele pode danificar o console.';

// Manda um comando e devolve o que o cartão responder, até achar "fim" ou passar o tempo.
async function falar(porta, comando, fim, ms = 2500) {
  const e = porta.writable.getWriter();
  await e.write(new TextEncoder().encode('\r\n' + comando + '\r\n'));
  e.releaseLock();
  const l = porta.readable.getReader(), letras = new TextDecoder();
  const relogio = setTimeout(() => l.cancel().catch(() => {}), ms);
  let texto = '';
  try {
    while (!fim.test(texto)) {
      const { value, done } = await l.read();
      if (done) break;
      texto += letras.decode(value, { stream: true });
    }
  } finally {
    clearTimeout(relogio);
    l.releaseLock();
  }
  return texto;
}

// "PS1", "PS2" ou "" se não respondeu; e a versão do programa do cartão.
async function estado(porta) {
  const t = await falar(porta, 'version', /[\r\n]Mode: PS[12][^]*[\r\n]/);
  return { modo: (t.match(/[\r\n]Mode: (PS[12])/) || [])[1] || '', versao: (t.match(/[\r\n]Version: (\S+)/) || [])[1] || '' };
}

// Só devolve modo PS1 se o cartão disser isso depois da mudança.
async function garantir_ps1(porta) {
  let e = await estado(porta);
  if (e.modo !== 'PS2') return { ...e, mudou: false };
  diz(T('Está em modo PS2. Mudando para PS1...'));
  await falar(porta, 'set mode ps1', /Set Mode: PS1/);
  await espera(1500);
  return { ...await estado(porta), mudou: true };
}

async function com_cartao(fazer) {
  if (!navigator.serial) return diz(T('Este navegador não fala com o PSXMemCard Gen2. Use o Chrome ou o Edge, num computador.'), true);
  let porta;
  try { porta = await navigator.serial.requestPort(); } catch { return diz(T('Nenhuma porta escolhida. Se não havia nenhum "Pico" na lista, a atualização não entrou: repita a partir do passo do BT1.'), true); }
  try {
    await porta.open({ baudRate: 115200 });
    await porta.setSignals({ dataTerminalReady: true }).catch(() => {});
    diz(T('Conferindo o modo...'));
    await fazer(porta);
  } catch { diz(T(NAO_VIU), true); }
  await porta.close().catch(() => {});
}

const LINUX = /Linux/.test(navigator.userAgent) && !/Android/.test(navigator.userAgent);
const NA_MAO = () => ' ' + T('Use o link "Baixe o arquivo", abaixo, e copie-o você para dentro do disco.');
const limite = (promessa, ms) => Promise.race([promessa, espera(ms).then(() => { throw new Error('demorou'); })]);

// O disco RPI-RP2 é o próprio PSXMemCard Gen2 em modo de atualização: gravar o arquivo nele é instalar.
async function gravar() {
  if (!window.showDirectoryPicker) return diz(T('Este navegador não grava direto no disco.') + NA_MAO(), true);
  let disco;
  try { disco = await showDirectoryPicker({ id: 'rpi-rp2', mode: 'readwrite' }); } catch {
    return diz(T('Nenhum disco escolhido.') + (LINUX ? ' ' + T('Se o Chrome recusou o disco ("contains system files"), veja a explicação para Linux, abaixo.') : ''), true);
  }
  const info = async () => (await (await disco.getFileHandle('INFO_UF2.TXT')).getFile()).text();
  try {
    if (!/Board-ID: RPI-RP2\s/.test(await info() + '\n')) throw 0;
  } catch { return diz(T('Esse não é o disco RPI-RP2. Nada foi gravado. Clique de novo e escolha o disco certo.'), true); }
  let dados;
  try {
    diz(T('Baixando o programa...'));
    const r = await fetch('sd2psx-link.uf2');
    dados = new Uint8Array(await r.arrayBuffer());
    const v = new DataView(dados.buffer);
    if (!r.ok || !dados.length || dados.length % 512 || v.getUint32(0, true) !== 0x0A324655 || v.getUint32(24, true) * 512 !== dados.length) throw 0;
  } catch { return diz(T('Não consegui baixar o programa. Nada foi gravado. Tente de novo.'), true); }
  diz(T('Gravando... não tire o cabo.'));
  try {
    const a = await (await disco.getFileHandle('sd2psx-link.uf2', { create: true })).createWritable();
    await limite(a.write(dados), 60000);
    await limite(a.close(), 60000);
  } catch { /* ele reinicia assim que recebe tudo, e o disco some no meio: quem decide é o teste abaixo */ }
  for (let i = 0; i < 40; i++) {
    try { await limite(info(), 3000); } catch {
      return diz(T('O PSXMemCard Gen2 reiniciou. Agora clique em Conferir para ver se entrou tudo certo.'));
    }
    await espera(1000);
  }
  diz(T('O disco ainda aparece aqui. Se a tela do PSXMemCard Gen2 acendeu, ele reiniciou: clique em Conferir. Se não, a gravação não terminou.') + NA_MAO(), true);
}

$('linux').hidden = $('esp-linux').hidden = !LINUX;
$('navegador').hidden = !!navigator.serial;

$('gravar').onclick = async e => {
  e.target.disabled = true;
  try { await gravar(); } finally { e.target.disabled = false; }
};

$('conferir').onclick = () => com_cartao(async porta => {
  await prontas;
  const e = await garantir_ps1(porta);
  if (e.modo === 'PS2') return diz(T('Ele está em modo PS2 e não mudou. Mude para PS1 no menu dele. Não o ponha no PlayStation assim.'), true);
  if (!e.modo) return diz(T(NAO_VIU), true);
  if (!e.versao.includes('-link')) return diz(T('Está em modo PS1, mas a atualização não entrou (versão {0}). Repita a partir do passo do BT1.', e.versao || '?'), true);
  if (versoes.cartao && e.versao !== versoes.cartao) return diz(T('Está em modo PS1, com a versão {0}. Esta página tem a {1}: para trocar, repita a partir do passo do BT1.', e.versao, versoes.cartao));
  diz(T('Tudo certo: modo PS1 e programa atualizado (versão {0}). Pode pôr no console.', e.versao), 'bom');
});
