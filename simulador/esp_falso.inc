// PsioSim: cartão de memória com a ponte do PS1 Link (comando 0x2A) e um ESP32 de mentira do outro lado.
// A conversa é a de ../esp32/menu_link.h, a mesma do ESP32 de verdade; só o rádio é inventado.
// PSIO_ESP=1 liga (ou 2: na entrada 2); PSIO_ESP=mudo é o cartão sem o ESP32.
// PSIO_ESP_REDES=N muda quantas redes existem; PSIO_ESP_PERDE=N estraga uma a cada N mensagens;
// Com o jogo de teste (jogo_conquistas/), julga duas conquistas com o espelho e o aviso do PS1 Link (link_core.h):
// o contador em 0x100000 passar de 900 e o X apertado. PSIO_ESP_EXTRA=N vigia mais N bytes espalhados;
// PSIO_ESP_LIGADO=1 já começa conectado. PSIO_ESP_DETALHE=1 conta o que passou (sem as senhas). A senha certa das redes é "senha123".
namespace PsioEsp
{
using Relogio = std::chrono::steady_clock;

static int64_t ms(void)
{
 return std::chrono::duration_cast<std::chrono::milliseconds>(Relogio::now().time_since_epoch()).count();
}

static const char* Opcao(const char* nome)
{
 const char* v = getenv(nome);
 return v ? v : "";
}

struct RadioFalso final : Radio
{
 int64_t busca = 0, tentou = 0;
 std::string rede = *Opcao("PSIO_ESP_LIGADO") ? "Sala do PS1" : "", senha, ligada;

 void procurar() override { busca = ms() + 2500; }

 bool achadas(std::vector<Rede>& r) override
 {
  static const std::vector<Rede> fixas = {
   { "Sala do PS1", -48, true }, { "Vizinho 2G", -71, true }, { "Padaria São João", -80, false },
   { "Sala do PS1", -66, true }, { "", -50, true }, { "Rede com nome comprido de 32 let", -60, true },
   { "\xE3\x83\x97\xE3\x83\xAC\xE3\x82\xA4 PS1", -74, true }, { "Some depois", -83, true } };
  if(ms() < busca)
   return false;
  r = fixas;
  if(*Opcao("PSIO_ESP_REDES"))
  {
   r.clear();
   for(int i = 0; i < atoi(Opcao("PSIO_ESP_REDES")); i++)
    r.push_back({ "Rede de teste " + std::to_string(i + 1), -40 - i, i % 5 != 0 });
  }
  return true;
 }

 void conectar(const std::string& r, const std::string& s) override
 {
  rede = r;
  senha = s;
  ligada.clear();
  tentou = ms();
 }

 void esquecer(void) override { rede.clear(); senha.clear(); }

 int estado(std::string& r, int& sinal, uint8_t ip[4]) override
 {
  r = rede;
  if(rede.empty())
   return CV_SEM_REDE;
  if(ms() - tentou < 3000)
   return CV_CONECTANDO;
  if(rede == "Some depois")
   return CV_NAO_ACHOU;
  if(!senha.empty() && senha != "senha123")
   return CV_SENHA_ERRADA;
  sinal = -52;
  ip[0] = 192; ip[1] = 168; ip[2] = 0; ip[3] = 42;
  return CV_CONECTADO;
 }
};

struct Linha { int64_t quando; std::string bytes; };
static RadioFalso radio;

// PSIO_ESP_CONTA=1 já começa com a conta ligada. Para entrar: qualquer nome e a senha "senha123".
struct ContaFalsa final : Conta
{
 int64_t quando = 0;
 int e = *Opcao("PSIO_ESP_CONTA") ? CV_CONTA_LIGADA : CV_CONTA_NENHUMA, onde = CV_AVISO_DIREITA;
 std::string nome = *Opcao("PSIO_ESP_CONTA") ? "tester" : "", senha;

 int estado(std::string& n) override
 {
  if(e == CV_CONTA_ENTRANDO && ms() - quando > 2000)
   e = nome == "sumiu" ? CV_CONTA_SEM_RESPOSTA : senha == "senha123" ? CV_CONTA_LIGADA : CV_CONTA_RECUSADA;
  n = nome;
  return e;
 }
 void entrar(const std::string& n, const std::string& s) override { nome = n; senha = s; quando = ms(); e = CV_CONTA_ENTRANDO; }
 void sair(void) override { nome.clear(); e = CV_CONTA_NENHUMA; }
 void aviso(int o) override { onde = o; }
 bool acesa = true;
 void luz(bool l) override { acesa = l; fprintf(stderr, "[esp] luz %s\n", l ? "acesa" : "apagada"); }
 bool luz(void) override { return acesa; }
};
static ContaFalsa conta;
static MenuLink menu(radio, conta);
static std::deque<Linha> chegando;
static std::string descer;           // a fila do cartão: 1024 bytes
static int64_t ouvido;
static unsigned trocas, estragadas;

static bool Ativo(int porta)
{
 const char* v = Opcao("PSIO_ESP");
 return *v && (porta == (*v == '2' ? 1 : 0));
}

// O jogo em andamento: o que live.cpp do PS1 Link faz, com duas conquistas fixas no lugar das do site.
struct Jogo
{
 ps1link::Mirror espelho;
 ps1link::Popups avisos;
 bool ativo = false, ganhou[2] = {}, x_antes = true, com_som = false;
 int64_t quadro = 0, contou = 0, comecou = 0;
 unsigned julgados = 0, valeram = 0, subiu = 0;

 void Comecar(const std::string& s)
 {
  fprintf(stderr, "[esp] jogo %s hash ", s.substr(17).c_str());
  for(int i = 1; i < 17; i++)
   fprintf(stderr, "%02x", (uint8_t)s[i]);
  fprintf(stderr, "\n");
  *this = Jogo();
  ativo = true;
  comecou = ms();
  espelho.clear(true, true, 16, ps1link::table_bytes_of(s[0]));
  com_som = (uint8_t)s[0] == ps1link::FRAME_GAME_PLUS_SOUND;
  for(int i = 0; i < 4; i++)
   espelho.want(0x100000 + i);
  espelho.want(0x100005);
  for(int i = 0; i < atoi(Opcao("PSIO_ESP_EXTRA")); i++)
   espelho.want(0x100010 + i * 7);
 }

 void Ganhar(int n, const char* nome)
 {
  ganhou[n] = true;
  fprintf(stderr, "[esp] CONQUISTA: %s, %.1f s depois do começo\n", nome, (ms() - comecou) / 1000.0);
  avisos.sound = com_som;
  if(conta.onde != CV_AVISO_NAO)
  {
   uint8_t figura[32 * 32 * 3];
   for(int i = 0; i < 32 * 32; i++)
    figura[i * 3] = 255, figura[i * 3 + 1] = i / 4, figura[i * 3 + 2] = (i & 31) * 8;
   avisos.add("CONQUISTA DESBLOQUEADA +2 1/46", nome, ps1link::popup_icon(figura, 32, 32), (uint32_t)ms(), conta.onde == CV_AVISO_DIREITA);
  }
 }

 void Quadro(const std::string& s)
 {
  quadro = ms();
  avisos.frame(espelho.down);
  valeram += ps1link::Mirror::elapsed_of((const uint8_t*)s.data(), s.size());
  subiu += s.size();
  if(espelho.frame((const uint8_t*)s.data(), s.size(), (uint32_t)ms()))
  {
   uint8_t b[4], x;
   julgados++;
   for(int i = 0; i < 4; i++)
    espelho.read(0x100000 + i, b[i]);
   espelho.read(0x100005, x);
   uint32_t n = b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24;
   if(!ganhou[0] && n >= 900 && n < 1000000)
    Ganhar(0, "Quinze segundos");
   if(!ganhou[1] && !x_antes && !(x & 0x40))
    Ganhar(1, "Apertou o X");
   x_antes = !(x & 0x40);
  }
  // PSIO_ESP_AVISO=N: ganha uma conquista a cada N segundos, em qualquer jogo
  static int64_t avisou;
  if(atoi(Opcao("PSIO_ESP_AVISO")) && ms() - std::max(comecou, avisou) > atoi(Opcao("PSIO_ESP_AVISO")) * 1000)
  {
   avisou = ms();
   Ganhar(0, *Opcao("PSIO_ESP_TITULO") ? Opcao("PSIO_ESP_TITULO") : "Aviso de teste");
  }
  if(*Opcao("PSIO_ESP_DETALHE") && ms() - contou > 5000)
  {
   contou = ms();
   fprintf(stderr, "[esp] quadros %u, completos %u, falhas %u, recomeços %u, vigiados %zu, tabela %u de %u, recusados %zu, valeram %u quadros, subiram %u bytes\n", espelho.frames,
	espelho.whole, espelho.gaps, espelho.resets, espelho.watched(), espelho.table_used, espelho.capacity(), espelho.refused.size(), valeram, subiu);
  }
 }

 void Mandar(void);
};
static Jogo jogo;

void Jogo::Mandar(void)
{
 if(!ativo || ms() - quadro > 1500)
  return;
 uint32_t agora = (uint32_t)ms();
 std::string r = espelho.commands(agora);
 avisos.batch = ps1link::POPUP_BATCH_FAST;
 if(r.empty())
  r = avisos.commands(agora, espelho);
 if(!r.empty())
  chegando.push_back({ ms() + 25, r });
}

static void Subiu(const std::string& s)
{
 static unsigned conta;
 int perde = atoi(Opcao("PSIO_ESP_PERDE"));
 std::string p = s;
 trocas++;
 if(!strcmp(Opcao("PSIO_ESP"), "mudo") || s.size() > 96)  // o PS1 Link descarta as maiores
  return;
 if(((uint8_t)p[0] == ps1link::FRAME_GAME_PLUS || (uint8_t)p[0] == ps1link::FRAME_GAME_PLUS_SOUND) && p.size() > 17)
 {
  jogo.Comecar(p);
  return;
 }
 if((uint8_t)p[0] < 0x80)
 {
  jogo.Quadro(p);
  return;
 }
 if(perde && !(++conta % perde))
 {
  p[p.size() / 2] ^= 0x10;
  estragadas++;
 }
 std::string r = MenuLink::e_pedido((const uint8_t*)p.data(), p.size()) ? menu.atender((const uint8_t*)p.data(), p.size()) : "";
 if(perde && !r.empty() && !(++conta % perde))
 {
  r.erase(r.size() / 2, 1);
  estragadas++;
 }
 // parado, o ESP32 só olha o cartão a cada meio segundo
 int64_t agora = ms(), demora = agora - ouvido > 1500 ? 520 : 30;
 ouvido = agora;
 if(*Opcao("PSIO_ESP_DETALHE"))
  fprintf(stderr, "[esp] pedido %d seq %u (%zu bytes) -> %zu bytes em %d ms\n", p.size() > 2 ? p[2] : -1, p.size() > 1 ? (uint8_t)p[1] : 0, p.size(), r.size(), (int)demora);
 for(size_t i = 0; i < r.size(); i += 24)  // uma linha "link" por pacote
  chegando.push_back({ agora + demora + (int64_t)(i / 24) * 3, r.substr(i, 24) });
}

static size_t Disponivel(void)
{
 jogo.Mandar();
 while(!chegando.empty() && chegando.front().quando <= ms())
 {
  if(descer.size() + chegando.front().bytes.size() <= 1024)
   descer += chegando.front().bytes;
  chegando.pop_front();
 }
 return std::min<size_t>(descer.size(), 255);
}

// Um byte do console com o cartão no comando 0x2A. Devolve a resposta ao byte seguinte, ou -1 no fim.
struct Troca
{
 int fase = 0, max = 0, n = 0, vem = 0, i = 0;
 std::string sobe;

 int Byte(uint8_t b)
 {
  switch(fase)
  {
   case 0: max = b; fase = 1; return 0;
   case 1: n = b; vem = std::min<int>(Disponivel(), max); fase = 2; return vem;
   case 2: fase = 3; break;
   case 3:
	if(i < n)
	 sobe += (char)b;
	i++;
	break;
   default:
	descer.erase(0, vem);
	if(n)
	 Subiu(sobe);
	return -1;
  }
  if(i < std::max(n, vem))
   return i < vem ? (uint8_t)descer[i] : 0;
  fase = 4;
  return 0x47;
 }
};
}
