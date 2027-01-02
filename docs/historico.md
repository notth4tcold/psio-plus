# Histórico de versões

Da mais antiga para a mais nova. Versões anteriores em `saida/versoes/`. As TESTE 3, 3B e 4 pararam no PSIO real em 30/12/2026.
Na 4, o setor 2 veio com o cabeçalho (`00 02 02`) no lugar dos dados. A TESTE 5 iniciou um jogo, com capa errada e vibração presa.

A TESTE 5 troca a biblioteca de CD do kit por `src/cd.c`, que repete os acessos do menu original: setores lidos com
cabeçalho (modo 0xA0), interrupções reconhecidas com 7, sem o 0x40 do kit e `0x1F801020 = 0x1325`.
`PSIO_SIM_RIGIDO=1` faz o simulador exigir isso; são hipóteses tiradas desse teste, não medidas do cartucho.

## TESTE 7: carga mais rápida e capa na lista

- No firmware 2.8, 0x20, 0x21, 0x31 e 0x40 esperam a resposta do cartucho, com as mesmas escritas do 2.7.19
  (`comparar_comandos.py` com o terceiro argumento). No 2.7 nada mudou nesses comandos.
- Os setores 16 a 23 do jogo são lidos de uma vez.
- Parando 0,2 s sobre um jogo, a lista lê a pasta e mostra a capa (só no 2.8). Ao sair, o cartucho volta à raiz e
  `cart_conferir()` compara os nomes; se não baterem, a lista é relida. Select desliga as capas.
- Na tela do jogo, `L C J` são os quadros gastos com lista, capa e exame do jogo.

## TESTE 8B: capas em volta do selecionado e lista rápida

- Ficam na memória até 72 capas: as mais longe do jogo selecionado dão lugar às mais perto.
  Testado no simulador com 10, 46, 106 e 1000 jogos. O máximo na raiz é 1100 itens, contando arquivos.
- Sem preparo nenhum, as capas vêm das pastas: a do selecionado, depois as vizinhas.
- Opcional, mais rápido: `./capas.py /caminho/do/cartao` cria a pasta `CAPAS`, com `CAPAS00.DAT` (índice)
  e blocos de 17 capas (`CAPAS01.DAT`...), lidos em segundo plano. Refaça ao acrescentar jogos ou trocar capas.
- Para gastar menos leituras, `cart.c` junta os setores 0+1 e 2+3... O menu original não faz isso; então a primeira
  vez é lida dos dois jeitos, e só continua junto se o resultado for igual.
- Segurar a seta repete após 0,2 s, 20 vezes por segundo, e depois 30. Segurando, a lista para nas pontas.
- Ao voltar de um jogo, a lista sai de uma cópia na memória e o cartucho é conferido (`raiz_garantir`).

## TESTE 9: a lista não espera o cartão

- `fundo.c`: o carregamento é uma tarefa com pilha própria, que roda no tempo que sobra de cada quadro. Toda espera
  do CD e do cartucho chama `fundo_ceder()`. Antes de usar o CD fora dela, chame `fundo_parar()`.
- Capas na lista também no firmware 2.7 (só testado no simulador). Os `CAPASnn.DAT` continuam só no 2.8.
- `PSIO_SIM_LENTO=150` atrasa cada comando e leitura em 150 ms no simulador; sem isso ele esconde travadas.
- O diagnóstico mostra `QUADROS PERDIDOS` com a lista na tela: o certo é 0.

## TESTE 10: partida curta

- Ao ligar, espera 20 quadros em vez de 170. Se o cartucho não responder certo, repete tudo com os 170.
- O menu adianta 10 capas para cada lado (`PERTO`): a atual, uma abaixo, uma acima, e assim por diante. Depois
  deixa lida a pasta do selecionado, para ele abrir mais rápido.
- A capa do selecionado vem antes do papel de parede; o tipo do cartão só é lido ao abrir as informações.
- O diagnóstico mostra em quanto tempo vieram a lista e a primeira capa, o tempo por capa e a divisão entre
  comandos e leituras.

## TESTE 11: tela de carregamento

- Ao ligar, uma barra mostra as etapas e depois as capas em volta do primeiro jogo. A lista abre com elas prontas, ao
  apertar um botão, ou em 20 s no máximo.
- No 2.8, a seleção não manda mais o 0x21(2), como no 2.7.19. Entre pastas, a volta à raiz não manda o 0x40(0); se
  o conteúdo não conferir, passa a mandar.

## TESTE 12: pasta CAPAS

- Os arquivos de `capas.py` ficam na pasta `CAPAS`, que não aparece na lista. Os que a versão anterior deixava na raiz são
  apagados ao rodar o `capas.py`.
- Pastas com nome quase igual (só muda a pontuação) ficam fora desses arquivos: as capas delas vêm das pastas.

## TESTE 13: aparência retrô

- `ferramentas/fonte.py` desenha a letra (5x7 pontos, com acentos), os botões e o fundo, e grava `src/fonte.h`; `gerar.py` o chama.
  Nos textos, `B_XIS`, `B_START` etc. viram o desenho do botão. Quando a bola confirma, o rodapé troca os dois.
- Cada tela usa `cabecalho()`, `janela()`, `selecao()` e `rodape()`. Mudar a aparência é mudar essas funções.
- Os tempos de carga do jogo saíram da tela do jogo e foram para o diagnóstico.
- `capas.py` sem argumento procura o cartão, cria `cover.bmp` a partir de PNG ou JPG da pasta do jogo (com o ImageMagick)
  e lista os jogos sem capa.

## TESTE 14: visual Noite

- Escolhido entre as seis opções de `docs/desenhos/` (`python3 docs/desenhos/opcoes.py` refaz as imagens).
- `ferramentas/letras.txt` guarda a letra lisa (Liberation Sans, licença SIL OFL 1.1), feita por `ferramentas/rasterizar.py`; `ferramentas/fonte.py` a põe numa
  segunda textura. `escrever()` usa `LISA`, `NEGRITA` e `GRANDE`, ou `MIUDA`, a letra de pontos do rodapé e dos números.
- A lista tira "(USA)", "(Europe)" etc. do nome e mostra a região embaixo da capa. Se dois jogos vizinhos ficarem
  com o mesmo nome, mostra o nome inteiro. O número de discos aparece depois que a pasta é lida.
- O rodapé só tem os quatro botões principais; os outros estão em Opções > Botões do menu.

## TESTE 15: abertura do PlayStation (reprovada)

- Mandava 0x94(1) (fastboot desligado) para a BIOS fazer a abertura completa. No console da pessoa
  (ARM 2.8.12) "parou tudo de funcionar"; no simulador passava. Não repetir; a causa não foi investigada.

## TESTE 16: tela de início no visual Noite

- Parte do código da TESTE 14, e o início do jogo é igual ao dela. Só muda `animacao_inicio`: capa, nome e a barra âmbar.
- "Animação de início": Longa, Curta (padrão) ou Não, nos mesmos valores do menu original.

## TESTE 17: opções que salvam e explicam

- O formato das opções do 2.7.19 foi lido no `MENU.EXE` dele: igual ao do 2.6.28, com assinatura `94` e três campos que
  este menu não mexe (0x02, 0x06 música e 0x19 MemCard Pro). O menu agora lê e salva no 2.8; `comparar_comandos.py` confere a gravação.
  Confirmado no console em 2027-01-01.
- Embaixo da lista de opções há duas linhas de explicação (`a` e `b` na tabela de `tela_opcoes`).
- Fastboot no jogo fica desligado no modo Direto, como no 2.7.19. Com "Não", o console da pessoa (2.8.12) para na tela
  inicial do PS1 (memory card). O quadrado saiu da tela do jogo: o modo é o das opções.
- Animação: Longa (uns 3 s, a capa surge), Curta (1 s) e Não (tela vazia). Antes as três pareciam iguais.
- Cores: 0 é Azul de novo, e o âmbar ficou na posição 4, a de fábrica do menu original.
- Observado: no simulador, "Reiniciar o console" para numa tela preta (a TESTE 16 também).

## TESTE 18: tela inicial do PS1

- "Tela inicial do PS1" entra no lugar de "Reiniciar o console", que mandava os mesmos comandos (0x84 e 0x21(1)) sem dizer
  para onde ia. É o "Go to the PlayStation BIOS" do original; no 2.8, com as esperas do 2.7.19.
- Fastboot no jogo em "Não", no 2.8, agora manda a sequência completa do 2.7.19: 0x90, 0x83, 0x94, 0x98 (modo de áudio,
  byte 0x02 das opções) e 0x84, esperando cada resposta. Em "Sim" nada mudou. No console não resolveu: continua parando na tela inicial do PS1.
- No simulador, 0x84 seguido de 0x21(1) ou 0x22 deixa o leitor vazio. É suposição, não medida do cartucho.

## TESTE 19: última tentativa da abertura da Sony

- Com "Fastboot no jogo" em "Não", no 2.8, a região (0x25), 0x33, 0x27 e 0x86 também esperam a resposta, como no 2.7.19
  (`cart_preparar_abertura`). Na TESTE 18 só o fim da sequência esperava.
- Nesse caso a região "Automática" passa a ser a do console (letra da BIOS em 0xBFC7FF52), não a do jogo. O 2.7.19 manda a do
  jogo; a hipótese é que o console recusa o disco de outra região e cai na tela do Memory Card.
- Com "Sim", a sequência é a mesma de antes. "Usar o CD do console" (0x22) saiu: no console dava na mesma tela inicial.

## 1.0.20: nome Psio+ e abertura da Sony com a trava de região

- O menu passa a se chamar Psio+, com versão 1.0.N no lugar de TESTE N (`NOME`, `VERSAO` e `AUTORIA` em `src/main.c`).
  A cada versão sobe o último número.
- Num console Fat, a TESTE 19 com "Fastboot no jogo" em "Não" abriu um jogo da mesma região com a abertura
  da Sony e parou no Memory Card com jogo de outra região.
- "Não" agora só usa a abertura quando a região do disco (setor 4) é a do console (`abertura_da_sony`); os outros vão pelo
  fastboot. A explicação da opção diz a região do console, e a tela do jogo mostra "Abertura: Sony" ou "Só a do menu".
- Não testado em consoles de outras regiões: talvez aceitem jogos de outras regiões, mas a regra é a mesma para todos.
- A escolha automática foi aprovada no console em 2027-01-01, já na 1.0.22.
- Pastas do projeto reorganizadas: o que estava em `menu-novo/` foi para a raiz. O `MENU.SYS` gerado continuou idêntico.

## 1.0.21: ajustes de texto

- "Aperte um botão para pular" foi para baixo da etapa: estava em cima de "by notth4tcold".
- A explicação de "Fastboot no jogo" não cita mais um país. Ela já mudava conforme o console, mas parecia fixa no Japão.

## 1.0.22: nome Psio Plus

- O menu passa a se chamar Psio Plus, no lugar de Psio+. O protetor de tela usa a largura do nome para não sair da tela.

## 1.0.23: voltar ao menu de dentro do jogo (IGR, experimental)

- Opção "Voltar ao menu (IGR)", só no modo Direto e desligada de fábrica. No jogo, segurar L1+L2+R1+R2+Select+Start por meio
  segundo volta ao menu. L3 e R3 ficaram de fora: no modo digital o controle não os informa.
- `src/residente/` é um programa à parte, em 0x8000D000 (memória do sistema que a BIOS não usa). O vetor de exceções passa por ele,
  que lê o controle a cada 12 quadros, só quando a porta está livre, e segue para o tratador da BIOS.
- Ao sair: para DMA, som e vídeo; manda 0x09, 0x27(1), 0x25 com a região do console, 0x20(FFFF) e 0x27(0); zera a memória do
  jogo e salta para 0xBFC00000. O 0x27(0) é necessário no simulador: no modo menu os setores vêm com cabeçalho.
- Salva no byte 0x2E das opções, que os menus 2.6.28 e 2.7.19 não usam.
- No simulador voltou ao menu em 2.7 e 2.8, e o jogo de teste não perdeu leituras do controle. Não medido no console: se o
  0x20(FFFF) traz o MENU.SYS de volta com um jogo rodando. Jogos que trocam o vetor de exceções ou usam essa memória não terão IGR.
- No console (firmware 2.8), voltou ao menu no primeiro jogo; no segundo, não respondeu. Música e vídeos dos jogos ficaram mudos.

## 1.0.24: som do CD no modo Direto

- O PSIO entrega o som do CD pela entrada externa do SPU. No Direto, o 2.7.19 deixa na memória um programa que copia o volume do CD
  (0x1F801DB0) para o da entrada externa (0x1F801DB4) e liga essa entrada (0x1F801DAA). O nosso não fazia: música e vídeos
  ficavam mudos. Agora `src/residente/entrada.S` faz o mesmo que o modo K1V4, com ou sem IGR. Os outros modos
  (K1V5, Vib Ribbon, SPU half e full) ainda não existem no Direto.
- IGR: instala mesmo se o vetor de exceções já estiver desviado (não testado), lê o controle em jogos que deixam a porta aberta ou
  um aviso pendente, e aceita o controle em configuração. Não se sabe qual desses casos fez o segundo jogo não responder.
- No modo Direto, a tela do jogo mostra "Sair (IGR)": Sim ou Não.
- No console: o som da música e dos vídeos voltou. O IGR saiu do jogo, mas o menu abriu com "Erro -2 ao ler a lista".

## 1.0.25: volta do IGR conferida

- Erro -2: o setor 0 veio sem a lista de pastas; o MENU.SYS abriu, mas o cartucho não estava direito no modo menu.
- O IGR agora manda o 0x40(0) antes de voltar à raiz, como o menu original ao sair de um jogo, espera mais e confere se o setor 2
  começa com "DTY". Se não, repete até 5 vezes.
- O menu, ao abrir, também desliga e liga o modo menu de novo se o cartucho responde ao ID mas não entrega os dados ou a lista.
- `PSIO_SIM_VOLTA_RUIM=N` faz o simulador falhar assim. A causa exata no cartucho não foi medida.
- No console: demorou e deu o mesmo erro -2, agora já na primeira volta. Com a 1.0.23 a primeira volta dava certo e a segunda não.

## 1.0.26: diagnóstico da volta do IGR

- A saída do jogo voltou à sequência da 1.0.24, sem o 0x40(0) e sem a leitura de conferência.
- Se a lista falhar, o menu tenta seis jeitos (`volta_tentar`) e avisa qual serviu; se nenhum servir, `tela_volta` mostra as respostas
  do cartucho e oferece reiniciar com o 0x91 sozinho. 0x86(0) e 0x33(0) são suposições: o menu original só manda com 1.
- No console, quatro jogos seguidos: em dois a volta foi direta; nos outros dois funcionou no jeito 5, o do 0x33(0) (o 0x86(0) já tinha ido
  no jeito 4). Depende do jogo.

## 1.0.27: volta do IGR sem demora

- Se o cartucho responde ao ID mas não entrega os dados, o menu manda logo 0x27(0), 0x27(1), 0x86(0), 0x33(0), 0x40(0) e 0x20(raiz)
  (`volta_do_jogo`), sem a espera longa. A tela com as respostas do cartucho continua, só para quando nada resolver.
- Saiu da tela do jogo a linha "Sair (IGR)", que era só para o teste.
- Aprovada no console (firmware 2.8) em 2027-01-01.

## 1.0.28 (em pesquisa, não publicada): Link, Wi-Fi e conquistas

- Opções, Link: só abre com o ESP32 respondendo; senão diz o que falta. Dentro: Wi-Fi, conta do RetroAchievements, conquistas
  no jogo, aviso no canto direito (ou no meio, ou nenhum) e som da conquista.
- Wi-Fi: procura redes, pede a senha e conecta um ESP32 ligado ao cartão de memória (ver `esp32/`). Uma troca por
  quadro, sem espera; a senha não passa pelo PSIO. Só no emulador, com cartão e ESP32 de mentira: senha certa e errada, rede
  aberta, 30 redes, cartão na entrada 2, sem cartão, sem ESP32 e com mensagens estragadas. No console: não testado.
- Não funciona se o controle só responder pela rotina da BIOS (plano B de `controle.c`): a tela diz que não achou o cartão.
- Conquistas no jogo: o agente do PS1 Link junto do som do Direto e do IGR, num programa só (ver `esp32/README.md`). Desligada,
  vai para a memória o mesmo programa da 1.0.27, byte a byte. Só no emulador, com um jogo de teste: duas conquistas, aviso na
  tela, disco lendo sem erro, nenhum quadro perdido, IGR e segundo jogo. Com a tabela cheia, as conquistas valem sem o aviso.
- Não dá no Midboot (o console reinicia), nem em jogo que troque o tratador da BIOS ou use essa parte da memória.
- `esp32/instalar.py`: página que grava o ESP32 e entrega o arquivo do cartão de memória. Só a página foi testada, sem aparelhos.

- No console (2027-01-02): página instaladora, Wi-Fi e login funcionaram. Crash Bandicoot ficou quase injogável e nenhuma conquista contava.

## 1.0.29 e 1.0.30: conquistas no console

- 1.0.29: ícones de Wi-Fi e troféu no alto da lista; luz da placa com cores; relatos a cada 2 a 8 quadros, e não em todos. Não
  resolveu a lentidão.
- A causa: o Crash liga o relógio 2 a uns 1000 avisos por segundo. A troca com o cartão, de até 2 ms, desistia a cada aviso e era
  refeita umas 12 vezes por quadro. No emulador: 30 quadros por segundo sem conquistas, 11 a 16 com elas.
- 1.0.30: uma tentativa por vez, e trocas de menos de 1 ms em jogo com relógio ligado. Voltou aos 30, com os relatos chegando.
- O aviso aparecia como um risco em jogo de 30 quadros: a cópia agora vem sempre do quadro que está na tela.
- As tabelas caíram para 2152 e 1272 bytes; o menu recusa um ESP32 com a versão antiga.
- ESP32: sem rede própria e sem baixar os ícones antes da hora. Ele reiniciou duas vezes no meio do jogo; um teste da PSRAM achou um bit
  trocado em mais de 9 mil passadas. Causa não confirmada (memória ou energia). Se reiniciar, retoma o jogo.
- No console: Crash liso e a primeira conquista de verdade, sem reinício em mais de 7 minutos.

## 1.0.31: som, aviso e luz

- Aviso por 8 segundos, com quantas conquistas do jogo já foram ("CONQUISTA +2 1/46").
- Três sons (Clássico, Moeda e Fanfarra) e três volumes, que tocam ao escolher. O menu escreve o som no residente (`res_som`).
- Link, Luz da placa: quem guarda a escolha é o ESP32.
- "Opções salvas" não esconde mais os ícones, e some em 4 segundos.
- No emulador, com o jogo de teste e o Crash. No console (2027-01-02): aprovada.

## Site e Psio Plus Link 1.0.0

- A programação do ESP32 ganhou versão própria (`esp32/versao.h`), separada da do menu. A do PSXMemCard é a do PS1 Link, sem mudança nossa.
- Site em `site/`: Início, Psio Plus Link (era a página instaladora) e Cartão e capas.
- Psio Plus Link: instalador em português, com esptool-js. Atualiza sem apagar o Wi-Fi e a conta, e recusa placa de outro modelo.
- Cartão e capas: instala o menu, guarda o antigo em `CAPAS/MENU-ANTIGO.SYS`, baixa capas do psx-covers pelo código do jogo, aceita imagens próprias e cria o MULTIDISC.LST.
- Testado no Chrome com aparelhos e cartão simulados. Com placa e cartão de verdade: não testado.
- No cartão de verdade (2027-01-02): abriu, baixou as capas que faltavam e criou a pasta CAPAS, conferida byte a byte. A placa: não testada.

## 1.0.32: idiomas e logo

- Menu e site em português, inglês, espanhol e japonês. Os textos ficam em `ferramentas/idiomas.txt` e `site/idiomas.txt`, com o
  português como chave. `gerar.py` para se faltar uma tradução.
- O idioma vai na posição 0x16 das opções (firmware 2.8) ou 0x19 (2.7): a que o menu original de cada uma não usa, com 0xA0 somado
  para não confundir com um valor antigo. Sem idioma salvo, o menu pergunta ao ligar.
- Letras japonesas: 311, da Noto Sans CJK JP, numa textura à parte. Nomes de pasta em japonês continuam sem suporte.
- Logo "Noite", a lua com o mais: tela de carregamento, site e README.
- O aviso de conquista durante o jogo ainda sai só em português: quem o escreve é o ESP32.
- No emulador, com firmware 2.7 e 2.8 simulados. No console (2027-01-02): aprovada.

## Site no ar (2027-01-02)

- `make` monta o site e sobe um container (Caddy) que volta com o computador. De fora: Cloudflare, Origin Rule e roteador na porta 8017.
- O Cloudflare exige https até a origem (525 sem ele); basta o certificado feito pelo próprio Caddy, no modo "Full". Em "Full (strict)" daria 526.
- Segurança: o site é só arquivos, sem banco nem formulário. CSP que só aceita programa do próprio site, container sem privilégios e só de leitura.
- Psio Plus Link 1.0.1: desligados o servidor web e a atualização pela rede, que vinham do PS1 Link sem senha. Na placa de verdade (2027-01-02): instalada pela página do site; Wi-Fi e conquistas funcionando.

## 1.0.33: senha escondida

- As senhas do Wi-Fi e da conta aparecem com asteriscos. Select mostra e esconde, e o olho no campo diz como está.
- No emulador, conectando com a senha escondida. No console (2027-01-02): aprovada.
- Conquista zerada no site só volta a valer ao reabrir o jogo: a placa pergunta ao site o que já foi ganho quando o jogo começa.

## 1.0.34 e Psio Plus Link 1.0.2: esquecer a rede

- No Wi-Fi, Triângulo apaga da placa a rede e a senha, depois de confirmar. Com a placa na versão anterior, o menu pede para atualizar.
- Na lista, o troféu vem antes do Wi-Fi: dourado com a conta ligada, e o Wi-Fi verde quando conectado.
- No emulador, com placa nova e antiga. No console e na placa de verdade (2027-01-02): aprovados, com o esquecer a rede.
- Site: quando há menu ou programa da placa mais novo, a página diz "Atualização disponível" e o botão diz "Atualizar".
- O cartão saiu do leitor sem ejetar logo depois da atualização pela página, e o MENU.SYS ficou pela metade: o console travou ao abrir. O reparo do
  sistema de arquivos achou o menu inteiro, solto. A página agora mostra um aviso grande para ejetar, assim que começa a gravar.
- O Cloudflare manda o navegador guardar `.js` e `.css` por 4 horas, e a página ficava com o programa antigo. O endereço deles agora muda a cada versão.
- Atualização do menu pela página, com cartão de verdade (2027-01-02): 1.0.32 para 1.0.34, conferida byte a byte e aprovada no console. A faixa amarela some quando o cartão é ejetado.
