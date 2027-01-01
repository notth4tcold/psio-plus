// Cartucho PSIO simulado para o Mednafen (núcleo de PS1). Licença: GPL-2.0 ou
// posterior, a mesma do Mednafen.
//
// Reproduz o que o menu 2.6.28 espera do cartucho, deduzido do código dele. Não
// prova como o cartucho real se comporta. Ligado pelas variáveis de ambiente:
//   PSIO_SIM_CARTAO  pasta que faz o papel do cartão SD
//   PSIO_SIM_ESTADO  arquivo de 2048 bytes com o setor 2 (ver cartucho.py)
//   PSIO_SIM_TMP     pasta para os .cue temporários
//   PSIO_SIM_LENTO   ms que cada comando do cartucho e cada leitura demoram a mais
//   PSIO_SIM_VOLTA_RUIM  ao sair de um jogo, só volta direito na tentativa N+1 ou com o 0x33(0),
//                    como um console fez em 01/01/2027
//   PSIO_SIM_DETALHE se existir, registra todos os comandos do CD
//
// Entra dentro de um namespace; os #include ficam por conta de aplicar.py.

namespace PsioSim
{
namespace fs = std::filesystem;

struct Item { std::string nome; bool pasta; };

static fs::path raiz, atual, tmp, estado_arq;
static uint8 estado[2048];
static CDInterface* disco_menu = nullptr;
static CDInterface* disco = nullptr;
static std::map<std::string, CDInterface*> abertos;
static std::vector<Item> itens;
static size_t pag_nomes = 0;
static std::vector<uint8> arquivo;
static size_t arq_pos = 0;
static uint32 arq_tam = 0;
static std::string bloco;	// bytes recebidos em 1801 com o banco 1
static std::vector<uint8> args;	// bytes recebidos em 1802 com o banco 0
static bool jogou = false;
static int ruim = 0;
static bool modo_menu = false, midboot = false, reiniciar = false;
static int resposta = -1;
// 0x84 seguido de 0x21(1) ou 0x22: o PSIO sai de cena e o leitor do console está vazio.
// É suposição, tirada do "Go to the PlayStation BIOS" do menu original.
static bool saindo = false, fora = false;

static void Log(const char* f, ...)
{
 va_list a;
 va_start(a, f);
 fputs("[PSIO] ", stderr);
 vfprintf(stderr, f, a);
 fputc('\n', stderr);
 va_end(a);
}

static bool Ativo(void)
{
 static int ativo = -1;
 if(ativo < 0)
 {
  const char* c = getenv("PSIO_SIM_CARTAO");
  const char* e = getenv("PSIO_SIM_ESTADO");
  const char* t = getenv("PSIO_SIM_TMP");
  ativo = c && e && t;
  if(ativo)
  {
   raiz = fs::canonical(c);
   atual = raiz;
   tmp = t;
   estado_arq = e;
   std::ifstream(estado_arq, std::ios::binary).read((char*)estado, sizeof(estado));
   Log("cartao: %s", raiz.c_str());
  }
 }
 return ativo;
}

static std::string Maiusc(std::string s)
{
 for(char& c : s)
  c = toupper((unsigned char)c);
 return s;
}

static void Listar(void)
{
 itens.clear();
 arquivo.clear();
 std::error_code ec;
 for(const auto& e : fs::directory_iterator(atual, ec))
  itens.push_back({ e.path().filename().string(), e.is_directory() });
 std::sort(itens.begin(), itens.end(), [](const Item& a, const Item& b) { return Maiusc(a.nome) < Maiusc(b.nome); });
 pag_nomes = 0;
 Log("pasta \"%s\": %u itens", atual == raiz ? "/" : atual.filename().c_str(), (unsigned)itens.size());
}

// Acha um nome na pasta atual sem diferenciar maiúsculas, como em FAT.
static fs::path Achar(const std::string& nome)
{
 std::error_code ec;
 for(const auto& e : fs::directory_iterator(atual, ec))
  if(!e.is_directory() && Maiusc(e.path().filename().string()) == Maiusc(nome))
   return e.path();
 return {};
}

static CDInterface* AbrirImagem(const fs::path& bin)
{
 auto it = abertos.find(bin.string());
 if(it != abertos.end())
  return it->second;

 fs::path cue = bin;
 cue.replace_extension(".cue");
 if(!fs::exists(cue))
 {
  const char* modo = (fs::file_size(bin) % 2352) ? "MODE1/2048" : "MODE2/2352";
  // o Mednafen só aceita caminhos simples dentro do .cue: usa um atalho ao lado
  std::string base = "img" + std::to_string(abertos.size());
  fs::path atalho = tmp / (base + ".bin");
  std::error_code ec;
  fs::remove(atalho, ec);
  fs::create_symlink(bin, atalho);
  cue = tmp / (base + ".cue");
  std::ofstream(cue) << "FILE \"" << base << ".bin\" BINARY\n  TRACK 01 " << modo << "\n    INDEX 01 00:00:00\n";
 }
 CDInterface* d = nullptr;
 try
 {
  d = CDInterface::Open(&::Mednafen::NVFS, cue.string(), false, 0);
 }
 catch(std::exception& e)
 {
  Log("nao abriu %s: %s", bin.c_str(), e.what());
  return nullptr;
 }
 abertos[bin.string()] = d;
 return d;
}

static bool Trocar(CDInterface* d)
{
 if(!d || d == disco)
  return false;
 disco = d;
 return true;
}

static bool SelecionarImagem(const fs::path& p)
{
 Log("jogo: %s", p.filename().c_str());
 return Trocar(AbrirImagem(p));
}

static bool ComandoSelecionar(unsigned id)
{
 if(id == 0xffff)
 {
  atual = raiz;
  Listar();
  return Trocar(disco_menu);
 }
 if(id >= itens.size())
 {
  Log("ERRO: item %u nao existe", id);
  return false;
 }
 const fs::path p = atual / itens[id].nome;
 if(itens[id].pasta)
 {
  atual = p;
  Listar();
  return Trocar(disco_menu);
 }
 return SelecionarImagem(p);
}

static bool ComandoDisco(unsigned n)
{
 if(!n)
  return false;
 fs::path lst = Achar("MULTIDISC.LST");
 if(lst.empty())
 {
  Log("ERRO: comando 40(%u) sem MULTIDISC.LST", n);
  return false;
 }
 std::ifstream f(lst);
 std::string l;
 for(unsigned i = 0; std::getline(f, l);)
 {
  while(!l.empty() && (l.back() == '\r' || l.back() == ' '))
   l.pop_back();
  if(!l.empty() && ++i == n)
  {
   fs::path p = Achar(l);
   return !p.empty() && SelecionarImagem(p);
  }
 }
 return false;
}

static void ComandoArquivo(void)
{
 const std::string nome = bloco.c_str();
 const fs::path p = Achar(nome);
 arquivo.clear();
 arq_pos = 0;
 if(!p.empty())
 {
  std::ifstream f(p, std::ios::binary);
  arquivo.assign(std::istreambuf_iterator<char>(f), {});
 }
 arq_tam = arquivo.size();
 Log("arquivo \"%s\": %u bytes", nome.c_str(), arq_tam);
}

static bool BlocoValido(void)
{
 unsigned soma = 0;
 for(uint8 c : bloco)
  soma += c;
 const bool ok = bloco.size() == 256 && args.size() == 4 && args[0] == 0x55 && args[1] == 0xaa && args[2] == (soma & 0xff) && args[3] == ((soma >> 8) & 0xff);
 if(!ok)
  Log("ERRO: bloco invalido (%u bytes, %u de fecho)", (unsigned)bloco.size(), (unsigned)args.size());
 return ok;
}

// Criar o arquivo ".retirado" na pasta equivale a tirar o cartão SD.
static bool CartaoFora(void)
{
 std::error_code e;
 return fora || (Ativo() && fs::exists(fs::path(getenv("PSIO_SIM_CARTAO")) / ".retirado", e));
}

// O menu 2.7.19 (firmware 2.8) espera ID 0x17 e lê o arquivo em setores seguidos.
static bool FirmwareNovo(void) { return estado[0x0b] >= 0x28; }

// Devolve true quando o disco visível muda.
static bool Comando(uint8 c)
{
 const unsigned a = args.empty() ? 0 : args.back();
 bool mudou = false;
 static const bool detalhe = getenv("PSIO_SIM_DETALHE") != nullptr;

 if(detalhe)
 {
  std::string t;
  for(uint8 x : args)
  {
   char h[8];
   snprintf(h, sizeof(h), " %02x", x);
   t += h;
  }
  Log("  > %02x%s", c, t.c_str());
 }
 resposta = -1;
 if(c < 0x20)
  ;	// comando normal do CD
 else if(c == 0x27)
 {
  // PSIO_SIM_VOLTA_RUIM=N: saindo de um jogo, os setores do menu só voltam depois de N tentativas
  static const int volta_ruim = getenv("PSIO_SIM_VOLTA_RUIM") ? atoi(getenv("PSIO_SIM_VOLTA_RUIM")) : 0;
  if(a && !modo_menu && jogou)
   ruim = volta_ruim, jogou = false;
  else if(a && !modo_menu && ruim > 0)
   ruim--;
  if(!a && disco != disco_menu)
   jogou = true;
  modo_menu = a;
  Log("modo menu: %u", a);
 }
 else if(modo_menu || c >= 0x80)
 {
  switch(c)
  {
   case 0x20:
	if(args.size() < 2)
	 Log("ERRO: selecao com %u bytes", (unsigned)args.size());
	else
	 mudou = ComandoSelecionar(args[args.size() - 2] | (args.back() << 8));
	break;
   case 0x21: case 0x22:
	if(saindo && (c == 0x22 || a == 1))
	{
	 fora = true;
	 Log("fora do PSIO");
	}
	break;
   case 0x33:
	if(!a)
	 ruim = 0;
	Log("comando 33(%02x)", a);
	break;
   case 0x84:
	saindo = true;
	Log("comando 84");
	break;
   case 0x24:
	if(BlocoValido())
	{
	 memcpy(estado + 0x300, bloco.data(), 256);
	 std::ofstream(estado_arq, std::ios::binary).write((const char*)estado, sizeof(estado));
	 Log("configuracao salva");
	}
	break;
   case 0x25:
	if(BlocoValido())
	 Log("regiao: \"%s\"", bloco.c_str());
	break;
   case 0x26:	// PSIO_SIM_ID_RUIM="0,1,6": pedidos (a partir de 0) que voltam 00
   {
	static int pedido = 0;
	const char* ruim = getenv("PSIO_SIM_ID_RUIM");
	const std::string alvo = "," + std::to_string(pedido++) + ",";
	resposta = (ruim && ("," + std::string(ruim) + ",").find(alvo) != std::string::npos) ? 0x00 : FirmwareNovo() ? 0x17 : 0x0f;
	break;
   }
   case 0x28: resposta = 3; break;
   case 0x31: ComandoArquivo(); break;
   case 0x40: mudou = ComandoDisco(a); break;
   case 0x50: case 0x51: case 0x52: case 0x53: case 0x54:
   case 0x55: case 0x56: case 0x57: case 0x58:
	Log("AVISO: comando de firmware %02x ignorado", c);
	break;
   case 0x91:
	Log("91: reiniciando o console com o jogo");
	midboot = reiniciar = true;
	break;
   default:
	Log("comando %02x(%02x)", c, a);
	break;
  }
 }
 if(c >= 0x20)
  bloco.clear();
 args.clear();
 return mudou;
}

// PSIO_SIM_RIGIDO=1: hipóteses tiradas do teste em um console real (30/12/2026).
// O cartucho sempre manda o setor com cabeçalho e, depois de um 0x40 no
// registrador 3 do banco 1, só volta a atender quando gravam 0 no banco 0 (o menu
// original faz isso ao iniciar o CD; a biblioteca do kit, não). Não é fato medido.
static bool Rigido(void)
{
 static const bool rigido = Ativo() && getenv("PSIO_SIM_RIGIDO") != nullptr;
 return rigido;
}
static bool surdo = false;
static bool SempreCabecalho(void) { return Rigido() && modo_menu; }

// reg = registrador - 1 + 3 * banco
static bool Escrita(unsigned reg, uint8 v)
{
 if(!Ativo())
  return false;
 static const bool escritas = getenv("PSIO_SIM_ESCRITAS") != nullptr;
 if(escritas)
  Log("w %u.%u %02x", reg / 3, reg % 3 + 1, v);
 if(Rigido())
 {
  if(reg == 0x05 && (v & 0x40))
   surdo = true;
  if(reg == 0x02 && v == 0x00)
   surdo = false;
  if(reg == 0x00 && v >= 0x20 && surdo)
  {
   Log("comando %02x ignorado (0x40 fora de hora)", v);
   resposta = -1;
   args.clear();
   return false;
  }
 }
 switch(reg)
 {
  case 0x00: return Comando(v);
  case 0x01: if(args.size() < 32) args.push_back(v); break;
  case 0x02: if(v == 0x40) bloco.clear(); break;
  case 0x03: if(bloco.size() < 256) bloco.push_back(v); break;
  case 0x05: if(v & 0x40) args.clear(); break;
 }
 return false;
}

static bool Resposta(uint8& v)
{
 if(resposta < 0)
  return false;
 v = resposta;
 if(getenv("PSIO_SIM_DETALHE"))
  Log("  < %02x", v);
 return true;
}

// Chamado quando um setor de dados vai ser entregue ao console.
static void Setor(uint8* s)
{
 if(!Ativo() || !modo_menu || ruim > 0)
  return;
 const int32 lba = AMSF_to_LBA(BCD_to_U8(s[12]), BCD_to_U8(s[13]), BCD_to_U8(s[14]));
 uint8* d = s + 24;

 // no firmware novo, a parte i do arquivo aberto fica no setor 3 + i
 const int32 partes = FirmwareNovo() ? (arquivo.size() + 2047) / 2048 : 0;
 if(lba < 0 || lba >= 3 + std::max<int32>(1, disco == disco_menu ? partes : 1) || (lba == 3 && disco != disco_menu))
  return;
 memset(d, 0, 2048);
 if(lba == 0)
 {
  // um byte por item, um byte extra que o menu descarta, e 0xFF até o fim
  memset(d, 0xff, 2048);
  const size_t n = std::min<size_t>(itens.size(), 2046);
  for(size_t i = 0; i < n; i++)
   d[i] = itens[i].pasta ? 0x10 : 0x20;
  d[n] = 0x20;
  pag_nomes = 0;
 }
 else if(lba == 1)
 {
  for(size_t i = 0; i < 32 && pag_nomes + i < itens.size(); i++)
   strncpy((char*)d + i * 64, itens[pag_nomes + i].nome.c_str(), 63);
  pag_nomes += 32;
 }
 else if(lba == 2)
 {
  memcpy(d, estado, 2048);
  for(int i = 0; i < 4; i++)
   d[0x200 + i] = arq_tam >> (8 * i);
 }
 else
 {
  if(FirmwareNovo())
   arq_pos = std::min<size_t>(arquivo.size(), (lba - 3) * 2048);
  const size_t n = std::min<size_t>(2048, arquivo.size() - arq_pos);
  memcpy(d, arquivo.data() + arq_pos, n);
  arq_pos += n;
 }
}

// Ciclos a mais antes de responder: o cartucho real precisa procurar no cartão SD.
static int32 Demora(uint8 c)
{
 static const int ms = (Ativo() && getenv("PSIO_SIM_LENTO")) ? atoi(getenv("PSIO_SIM_LENTO")) : 0;
 return (c >= 0x20 || c == 0x06) ? ms * 33868 : 0;
}

static CDInterface* AoInserir(CDInterface* d)
{
 disco_menu = disco = d;
 atual = raiz;
 Listar();
 return d;
}

// Ligar ou reiniciar: volta ao menu, menos quando o reinício foi pedido pelo 0x91.
static CDInterface* AoLigar(void)
{
 if(!Ativo() || !disco_menu)
  return nullptr;
 modo_menu = saindo = fora = false;
 bloco.clear();
 args.clear();
 resposta = -1;
 if(!midboot)
 {
  atual = raiz;
  Listar();
  disco = disco_menu;
 }
 midboot = false;
 return disco;
}
}

bool PsioSim_PediuReinicio(void)
{
 const bool r = PsioSim::reiniciar;
 PsioSim::reiniciar = false;
 return r;
}
