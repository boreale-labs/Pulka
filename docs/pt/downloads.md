<!-- translated from docs/downloads.md, sha256 e237f62e0449 -->
# Transferências

A página de um jogo no *Catálogo* acrescenta os seus pacotes às **Transferências**: o seu jogo base, as suas atualizações e os seus conteúdos adicionais, cada um um pacote. São instalados um a seguir ao outro. Cada pacote é instalado à medida que chega, lido do servidor por intervalos assinados (os pedidos `Range` do cliente Lantern): nada é escrito primeiro no cartão SD, por isso não ocupa espaço além da sua instalação. Um pacote obtido antecipadamente (veja abaixo) é lido a partir do seu ficheiro no cartão SD, que o cliente verificou em função do tamanho e do SHA-256 do servidor ao escrevê-lo, e que é eliminado depois de o pacote ser instalado.

## A fila

Cada jogo mostra os seus pacotes, com o seu progresso, a sua velocidade e o tempo que falta; as **Transferências** da barra lateral mostram quantos faltam e em que ponto estão, a partir de qualquer separador.

- Ⓐ num jogo ou num pacote: **Pausar** ou **Retomar**, **Tentar novamente**, ou **Remover** (o que foi instalado até ali é eliminado).
- As ações da própria fila: **Pausar tudo**, **Retomar tudo**, **Remover instalados**.
- Um pacote que a consola já tem não é instalado de novo.

A fila é guardada no cartão SD (`sd:/config/boreale/pulka/queue.json`). Uma transferência interrompida (Pulka fechado, consola desligada) fica em pausa no arranque seguinte, e a sua instalação continua de onde parou quando é retomada.

## Quando uma transferência para

Uma ligação perdida ou um servidor que não consegue responder por agora: o Pulka tenta de novo sozinho três vezes, a partir de onde parou, e depois o pacote diz porque falhou e o que fazer:

| Diz | O que fazer |
|---|---|
| ligação perdida, servidor indisponível | **Tentar novamente** quando o servidor voltar. Um servidor com dois endereços: **Usar o outro endereço do servidor**. |
| acesso recusado | O nome de utilizador ou a palavra-passe: **Editar o servidor**. |
| já não está no servidor | O pacote foi renomeado ou movido: **Procurá-lo no catálogo** volta a encontrá-lo. |
| chave do servidor não aceite | O servidor mostra outra chave: esqueça a antiga no seu perfil e depois volte a aceitá-lo. Veja [Certificados](servers.md#certificados). |
| espaço livre insuficiente | Liberte espaço no cartão SD e depois **Tentar novamente**. |
| pacote danificado | Um conteúdo do pacote não é o que devia ser: o ficheiro no servidor pode estar danificado. |

Um conteúdo que não está assinado pela Nintendo pára o seu pacote: pode ter sido alterado ou danificado. **Instalar mesmo assim** continua, por sua conta e risco.

## Instalar a partir de um URL

*Ajuda e sobre › Programador › Instalar a partir de um URL* instala um pacote a partir de um endereço HTTPS em segundo plano: nenhum diálogo bloqueia o ecrã, o seletor no cabeçalho mostra *A instalar nome · 34 %* com o resumo das transferências, e um aviso diz quando termina ou falha. Escolha de novo a mesma entrada para cancelar (nada dela fica na consola). Uma instalação de cada vez: a fila das transferências espera por ela, e é recusada enquanto uma transferência está a ser instalada.

## As Switch 2 Editions

Uma **Switch 2 Edition** é a versão para Switch 2 de um jogo da primeira Switch. Um servidor coloca-a sob esse jogo, não como outro jogo: o Catálogo mostra uma só capa, e a página do jogo tem uma linha para o **Jogo base** e outra para a **Switch 2 Edition**.

- **Numa Switch 2**, escolha qual instalar na página do jogo. *Instalar tudo* escolhe a Switch 2 Edition quando o servidor a tem; a linha *Jogo base* instala, em vez disso, o jogo da primeira Switch.
- **Numa primeira Switch**, a edição nunca é proposta: a consola não a consegue executar. Uma primeira Switch não mostra o que é feito só para a Switch 2: as Switch 2 Edition e os jogos Switch 2, as suas atualizações e conteúdos adicionais, os pacotes NUP e o homebrew disponibilizado só para a Switch 2. O que não se consegue saber continua visível.
- Depois de instalada, a Biblioteca indica *Switch 2 Edition* ao lado da versão do jogo. As atualizações e os conteúdos adicionais do jogo são listados como antes.

## Pacotes NUP

Um servidor pode oferecer um jogo como pacote **NUP**, o formato que os launchers da Switch 2 leem. O Pulka nunca o instala: **descarrega-o para a pasta `/Games/` do cartão SD**, e o launcher que instalou (N Launcher, NX2 BreRun…) executa-o.

- Os pacotes NUP são apenas para a Switch 2: uma primeira Switch não mostra os pacotes nem as suas definições. Um jogo que o servidor oferece como NUP e como pacote instalável aparece uma só vez, como instalável.
- **Jogos Switch numa Switch 2**: a consola não os pode instalar, por isso o Pulka coloca na mesma pasta um NSP, NSZ, XCI ou XCZ que não exija mais nada. Se nenhum launcher do cartão ler um **NSZ ou XCZ**, o Pulka propõe antes de o transferir **convertê-lo** em NSP ou XCI, ou transferi-lo tal como está. Na conversão cada conteúdo é verificado pelo seu SHA-256, não é pedida nenhuma chave nem alterada nenhuma assinatura, e depois o ficheiro transferido é apagado. O cartão precisa de espaço para os dois ao mesmo tempo.
- O ficheiro é escrito como `/Games/<jogo> [<id>][v<versão>].nup.part` e só é renomeado depois de o seu SHA-256 coincidir com o do servidor: uma transferência interrompida não deixa nada que um launcher tome por um jogo completo e continua de onde parou.
- Um cartão FAT32 não aceita ficheiros de 4 GiB ou mais. **Dividir os pacotes NUP grandes em partes** está em **Automático** por predefinição: o Pulka consulta o cartão uma vez (fixa brevemente um ficheiro temporário em 4 GiB e remove-o) e escreve um pacote maior em partes `….nup.001`, `….nup.002`… num cartão FAT32, e num só ficheiro num exFAT. Se não for possível saber (menos de cerca de 4 GiB livres), usam-se partes. Escolha **Sempre em partes** ou **Nunca (um só ficheiro)** para forçar.
- **Abrir em…** (na página de um jogo depositado, quando o Pulka foi iniciado a partir do menu homebrew) lista os launchers encontrados no cartão (`/switch/seedswap.nro`, `/switch/kgi/kgi.nro`, `/switch/nx2-flow/nx2-flow.nro`, `/switch/n-launcher/n-launcher.nro`, `/switch/nx2-brerun/nx2-brerun.nro`), fecha o Pulka e inicia o que escolher. Só aparecem os launchers que leem os ficheiros do jogo. O NX2 BreRun examina `/Games/` e `/nx2-flow/games/` e não tem definição para outra pasta. O nx2-flow e o N Launcher leem uma pasta cada: quando não é a pasta de depósito, o Pulka propõe defini-la (a linha `games=` de `/nx2-flow/menu.cfg` ou de `/switch/n-launcher/menu.cfg`). O launcher deixa então de listar os jogos da pasta anterior. O Pulka não move nem elimina nenhum ficheiro, e um jogo preparado pelo nx2-flow deixa de iniciar se mover o respetivo ficheiro. As outras linhas ficam, é guardada uma única vez uma cópia como `menu.cfg.pulka.bak` (volte a colocá-la sobre `menu.cfg` para anular), e um ficheiro que o Pulka não entende por completo fica como está: o Pulka indica então que pasta escolher no launcher. Para o SeedSwap, o Pulka propõe adicionar a pasta de depósito a `dump_dirs` em `config/seedswap/config.ini` quando o SeedSwap não a lê: as outras linhas ficam como estão, é guardada uma cópia como `config.ini.pulka.bak`, e nada é escrito quando o ficheiro é maior do que os 4096 bytes que o SeedSwap lê. O SeedSwap lê os ficheiros `.nup` que estão diretamente numa pasta, não partes (`.nup.001`) nem subpastas. A entrada só aparece quando um destes launchers está no cartão. Pode escrever outra pasta para os pacotes em *Preferências › Transferências › Pasta dos pacotes NUP › Outra pasta…*. O **KaiHEN Game Installer** (`/switch/kgi/kgi.nro`), um fork do SeedSwap, lê os mesmos formatos; para ele, o Pulka adiciona da mesma forma a pasta de depósito a `dump_dirs` em `config/kgi/config.ini`.
- Uma versão mais recente do mesmo jogo só substitui os ficheiros antigos depois de estar completa e verificada. **Remover de Games** (na página do jogo) apaga os ficheiros, nunca os jogos guardados do launcher.
- A lista do que foi depositado é `sd:/config/boreale/pulka/placed.json`. Nada é instalado: o jogo não está na lista da consola.

## Cópias dos dados guardados

*Preferências › Transferências › Cópias dos dados guardados* mantém os dados guardados dos teus jogos no cartão SD, em `sd:/config/boreale/pulka/saves/<title id>/`. **Copiar agora todos os dados guardados** copia os de cada jogo, de cada utilizador da consola; com **Copiar os dados guardados ao abrir o Pulka** (desligado de início) isso acontece em cada arranque, e a cópia antes de uma atualização (ligada) abrange o jogo que vai ser atualizado. Dados que não mudaram não são copiados de novo, ficam as 10 últimas cópias de cada utilizador, e `history.json` ao lado diz quando cada uma foi feita, de quem é, a versão do jogo e uma impressão digital do conteúdo. **Cópias no cartão SD** lista-as por jogo com o espaço que ocupam; dali ou do menu do jogo pode repor-se uma cópia. Copiar apenas lê os dados; o que um jogo transfere sozinho (BCAT) fica fora da cópia geral.

**Repor uma cópia.** A gravação atual é primeiro copiada para o cartão e essa cópia relida; só então é substituída, e o que foi escrito também é relido. Se a cópia precisar de mais espaço, a gravação é aumentada antes. Se a consola ficar sem energia ou o Pulka parar a meio, o Pulka avisa na abertura seguinte e propõe repor a gravação de antes ou deixar tudo como está. Nada é escrito até escolheres.

### Se vens do JKSV ou do Checkpoint

**Importar cópias do JKSV e do Checkpoint** junta às cópias de cada jogo as que estas aplicações deixaram no cartão SD, onde **Restaurar uma cópia guardada** as encontra, com o nome da aplicação. Os ficheiros delas só são lidos: nada é alterado nem apagado, e nenhum dado guardado é escrito. O jogo e o perfil vêm do que a aplicação escreveu: a nota que o JKSV põe na cópia ou, sem ela, o nome da pasta e uma cópia com o nome que o JKSV lhe dá; no Checkpoint, o ID do jogo na pasta e a alcunha depois da data. Uma cópia cujo jogo ou perfil não se possa saber, ilegível ou sem ficheiros fica de fora e é indicada. Uma segunda passagem não acrescenta o que já lá está, e estas cópias não contam para as 10 nem são apagadas.

### Enviá-las para um servidor

**Enviar para um servidor** (desligado no início) envia as cópias para um dos teus servidores, para não ficarem só no cartão SD. O Pulka pergunta antes e diz qual é o servidor. São cifradas na consola com uma chave da tua **frase de recuperação**, a mesma das [cópias cifradas do Pulka](servers.md): o servidor não as consegue ler, mas vê o jogo, a data, o tamanho e o nome da consola. A partir daí, depois de cada cópia sai a cópia mais recente de cada jogo e utilizador que o servidor não tem, e as gravações são copiadas sempre que o Pulka abre. Um envio interrompido continua onde estava. **Sincronizar agora** copia e envia logo; **Frase de recuperação** volta a mostrar as palavras. É preciso um servidor que aceite gravações cifradas e o direito a gravações na tua conta. Uma conta cheia não apaga nada: o Pulka avisa, e tu apagas gravações antigas na página web do servidor. Nunca se escreve numa gravação da consola. Nas gravações de um jogo no servidor, as enviadas assim aparecem como **Cifrado** e ali só se podem apagar.

## Definições

Sob a fila, e em [`config.json`](../config.md):

- A consola nunca entra em suspensão sozinha durante as transferências (nada a definir). *Preferências › Comandos e suspensão › Manter a consola acordada* mantém-na acordada enquanto o Pulka estiver aberto. Com *Luz dos comandos*, a luz HOME de um Joy-Con direito ou de um Pro Controller pulsa durante uma transferência e pisca quando uma falhou, até abrir este ecrã; com *Resposta háptica*, o comando vibra quando uma transferência termina ou falha.
- **Partilhar homebrews com a rede** (desativado por predefinição): veja [Servidores › Homebrew](servers.md#homebrew).
- **Ligações por transferência**, de 1 a 8 (4 por predefinição): quantos blocos de um pacote (de 2 a 8 MB cada, conforme a velocidade real e a memória livre da consola) são obtidos ao mesmo tempo de um servidor de biblioteca. São instalados por ordem, à medida que chegam, e um bloco interrompido continua onde parou. Quando a rede ou o servidor não acompanham, o Pulka abre menos ligações e depois volta à sua definição. Iniciado a partir do álbum, abre duas no máximo. Uma instalação a partir de um URL e a transferência de um pacote NUP abrem o mesmo número e continuam com uma só quando um pedido falha.
- **Transferir antecipadamente**: enquanto um pacote é instalado, o seguinte ou os dois seguintes são obtidos para o cartão SD, quando este tem espaço para eles e para a sua instalação; a sua instalação começa então a partir do ficheiro. Cada um ocupa o dobro do seu tamanho no cartão SD até ser instalado (desativado por predefinição).
- **Tenho um launcher para pacotes NUP** (desativado por predefinição) e **Dividir os pacotes NUP grandes em partes** (Automático por predefinição): veja *Pacotes NUP* acima.

## Antes da primeira instalação

Os jogos instalados desta forma precisam do sys-patch ou de sigpatches para arrancar. Quando o Pulka não encontra nenhum dos dois na consola, di-lo antes de instalar e pergunta se deve continuar.

Voltar ao [README](../../README.md).
