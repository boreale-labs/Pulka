<!-- translated from docs/downloads.md, sha256 e237f62e0449 -->
# Downloads

A página de um jogo no *Catálogo* adiciona os pacotes dele aos **Downloads**: o jogo base, as atualizações e os conteúdos adicionais, cada um um pacote. Eles são instalados um depois do outro. Cada pacote é instalado à medida que chega, lido do servidor por intervalos assinados (as requisições `Range` do cliente Lantern): nada é gravado antes no cartão SD, então ele não ocupa espaço além da própria instalação. Um pacote baixado antecipadamente (veja abaixo) é lido do arquivo dele no cartão SD, que o cliente conferiu com o tamanho e o SHA-256 do servidor ao gravá-lo, e que é excluído quando o pacote termina de ser instalado.

## A fila

Cada jogo mostra os pacotes dele, com o progresso, a velocidade e o tempo restante; os **Downloads** da barra lateral mostram quantos faltam e em que ponto estão, de qualquer aba.

- Ⓐ em um jogo ou um pacote: **Pausar** ou **Retomar**, **Tentar de novo**, ou **Remover** (o que ele já instalou é excluído).
- As ações da própria fila: **Pausar tudo**, **Retomar tudo**, **Remover instalados**.
- Um pacote que já está no console não é instalado de novo.

A fila é guardada no cartão SD (`sd:/config/boreale/pulka/queue.json`). Um download interrompido (Pulka fechado, console desligado) fica pausado na próxima inicialização, e a instalação dele continua de onde parou quando é retomada.

## Quando um download para

Uma conexão perdida ou um servidor que não consegue responder por enquanto: o Pulka tenta de novo sozinho três vezes, de onde parou; depois o pacote diz por que falhou e o que fazer:

| Diz | O que fazer |
|---|---|
| conexão perdida, servidor indisponível | **Tentar de novo** quando o servidor voltar. Um servidor com dois endereços: **Usar o outro endereço do servidor**. |
| acesso recusado | O nome de usuário ou a senha: **Editar o servidor**. |
| não está mais no servidor | O pacote foi renomeado ou movido: **Procurar no catálogo** o encontra de novo. |
| chave do servidor não aceita | O servidor mostra outra chave: esqueça a antiga no perfil dele e depois aceite-a de novo. Veja [Certificados](servers.md#certificados). |
| espaço livre insuficiente | Libere espaço no cartão SD e depois **Tentar de novo**. |
| pacote danificado | Um conteúdo do pacote não é o que deveria ser: o arquivo no servidor pode estar danificado. |

Um conteúdo que não é assinado pela Nintendo faz o pacote parar: ele pode ter sido alterado ou danificado. **Instalar mesmo assim** continua, por sua conta e risco.

## Instalar a partir de uma URL

*Ajuda e sobre › Desenvolvedor › Instalar a partir de uma URL* instala um pacote de um endereço HTTPS em segundo plano: nenhum diálogo bloqueia a tela, a pílula no cabeçalho mostra *Instalando nome · 34 %* com o resumo dos downloads, e um aviso informa quando termina ou falha. Escolha a mesma entrada de novo para cancelar (nada dela fica no console). Uma instalação por vez: a fila de downloads espera por ela, e ela é recusada enquanto um download está sendo instalado.

## As Switch 2 Editions

Uma **Switch 2 Edition** é a versão para Switch 2 de um jogo do primeiro Switch. Um servidor a coloca sob esse jogo, não como outro jogo: o Catálogo mostra uma só capa, e a página do jogo tem uma linha para o **Jogo base** e outra para a **Switch 2 Edition**.

- **Em um Switch 2**, escolha qual instalar na página do jogo. *Instalar tudo* escolhe a Switch 2 Edition quando o servidor a tem; a linha *Jogo base* instala, em vez disso, o jogo do primeiro Switch.
- **Em um primeiro Switch**, a edição nunca é oferecida: o console não consegue executá-la. Um primeiro Switch não mostra o que é feito só para o Switch 2: as Switch 2 Edition e os jogos de Switch 2, suas atualizações e conteúdos adicionais, os pacotes NUP e o homebrew oferecido só para o Switch 2. O que não dá para saber continua visível.
- Depois de instalada, a Biblioteca indica *Switch 2 Edition* ao lado da versão do jogo. As atualizações e os conteúdos adicionais do jogo são listados como antes.

## Pacotes NUP

Um servidor pode oferecer um jogo como pacote **NUP**, o formato que os launchers do Switch 2 leem. O Pulka nunca o instala: ele **baixa o pacote para a pasta `/Games/` do cartão SD**, e o launcher que você instalou (N Launcher, NX2 BreRun…) o executa.

- Os pacotes NUP são apenas para o Switch 2: um primeiro Switch não mostra os pacotes nem as configurações deles. Um jogo que o servidor oferece como NUP e como pacote instalável aparece uma só vez, como instalável.
- **Jogos de Switch em um Switch 2**: o console não pode instalá-los, então o Pulka coloca na mesma pasta um NSP, NSZ, XCI ou XCZ que não exija mais nada. Se nenhum launcher do cartão ler um **NSZ ou XCZ**, o Pulka oferece antes de baixar **convertê-lo** em NSP ou XCI, ou baixá-lo como está. Na conversão cada conteúdo é verificado pelo seu SHA-256, nenhuma chave é pedida e nenhuma assinatura é alterada, e depois o arquivo baixado é apagado. O cartão precisa de espaço para os dois ao mesmo tempo.
- O arquivo é escrito como `/Games/<jogo> [<id>][v<versão>].nup.part` e só é renomeado depois que seu SHA-256 confere com o do servidor: um download interrompido não deixa nada que um launcher tome por um jogo completo e continua de onde parou.
- Um cartão FAT32 não aceita arquivos de 4 GiB ou mais. **Dividir pacotes NUP grandes em partes** vem em **Automático** por padrão: o Pulka consulta o cartão uma vez (define por instantes um arquivo temporário em 4 GiB e o remove) e grava um pacote maior em partes `….nup.001`, `….nup.002`… num cartão FAT32, e em um único arquivo num exFAT. Se não for possível saber (menos de cerca de 4 GiB livres), usam-se partes. Escolha **Sempre em partes** ou **Nunca (um único arquivo)** para forçar.
- **Abrir em…** (na página de um jogo depositado, quando o Pulka foi iniciado pelo menu de homebrew) lista os launchers encontrados no cartão (`/switch/seedswap.nro`, `/switch/kgi/kgi.nro`, `/switch/nx2-flow/nx2-flow.nro`, `/switch/n-launcher/n-launcher.nro`, `/switch/nx2-brerun/nx2-brerun.nro`), fecha o Pulka e inicia o que você escolher. Só aparecem os launchers que leem os arquivos do jogo. O NX2 BreRun examina `/Games/` e `/nx2-flow/games/` e não tem configuração para outra pasta. O nx2-flow e o N Launcher leem uma pasta cada: quando ela não é a pasta de depósito, o Pulka oferece configurá-la (a linha `games=` de `/nx2-flow/menu.cfg` ou de `/switch/n-launcher/menu.cfg`). O launcher deixa então de listar os jogos da pasta anterior. O Pulka não move nem exclui nenhum arquivo, e um jogo preparado pelo nx2-flow deixa de iniciar se você mover o arquivo. As outras linhas ficam, uma cópia é guardada uma única vez como `menu.cfg.pulka.bak` (coloque-a de volta sobre `menu.cfg` para desfazer), e um arquivo que o Pulka não entende por completo fica como está: o Pulka diz então qual pasta escolher no launcher. Para o SeedSwap, o Pulka oferece adicionar a pasta de depósito a `dump_dirs` em `config/seedswap/config.ini` quando o SeedSwap não a lê: as outras linhas ficam como estão, uma cópia é guardada como `config.ini.pulka.bak`, e nada é gravado quando o arquivo é maior que os 4096 bytes que o SeedSwap lê. O SeedSwap lê os arquivos `.nup` que estão diretamente em uma pasta, não partes (`.nup.001`) nem subpastas. A entrada só aparece quando um desses launchers está no cartão. Outra pasta para os pacotes pode ser digitada em *Preferências › Downloads › Pasta dos pacotes NUP › Outra pasta…*. O **KaiHEN Game Installer** (`/switch/kgi/kgi.nro`), um fork do SeedSwap, lê os mesmos formatos; para ele, o Pulka adiciona da mesma forma a pasta de destino a `dump_dirs` em `config/kgi/config.ini`.
- Uma versão mais recente do mesmo jogo só substitui os arquivos antigos depois de estar completa e verificada. **Remover de Games** (na página do jogo) apaga os arquivos, nunca os saves do launcher.
- A lista do que foi depositado é `sd:/config/boreale/pulka/placed.json`. Nada é instalado: o jogo não está na lista do console.

## Cópias dos dados salvos

*Preferências › Downloads › Cópias dos dados salvos* mantém os dados salvos dos seus jogos no cartão SD, em `sd:/config/boreale/pulka/saves/<title id>/`. **Copiar agora todos os dados salvos** copia os de cada jogo, de cada usuário do console; com **Copiar os dados salvos ao abrir o Pulka** (desligado no início) isso acontece a cada abertura, e a cópia antes de uma atualização (ligada) cobre o jogo que vai ser atualizado. Dados que não mudaram não são copiados de novo, ficam as 10 últimas cópias de cada usuário, e `history.json` ao lado diz quando cada uma foi feita, de quem é, a versão do jogo e uma impressão digital do conteúdo. **Cópias no cartão SD** lista as cópias por jogo com o espaço que ocupam; dali ou do menu do jogo dá para restaurar uma. Copiar apenas lê os dados; o que um jogo baixa sozinho (BCAT) fica fora da cópia geral.

**Restaurar uma cópia.** O save atual é primeiro copiado para o cartão e essa cópia relida; só então ele é substituído, e o que foi gravado também é relido. Se a cópia precisar de mais espaço, o save é aumentado antes. Se o console ficar sem energia ou o Pulka parar no meio, o Pulka avisa na próxima abertura e oferece restaurar o save de antes ou deixar como está. Nada é gravado antes da sua escolha.

### Vindo do JKSV ou do Checkpoint

**Importar cópias do JKSV e do Checkpoint** acrescenta às cópias de cada jogo as que esses apps deixaram no cartão SD, onde **Restaurar uma cópia salva** as encontra, com o nome do app. Os arquivos deles são apenas lidos: nada é alterado nem apagado, e nenhum dado salvo é escrito. O jogo e o perfil vêm do que o app escreveu: a nota que o JKSV coloca na cópia ou, sem ela, o nome da pasta e uma cópia nomeada como o JKSV nomeia; no Checkpoint, o ID do jogo na pasta e o apelido depois da data. Uma cópia cujo jogo ou perfil não dá para saber, ilegível ou sem arquivos fica de fora e é citada. Uma segunda vez não acrescenta o que já está lá, e essas cópias não contam entre as 10 nem são apagadas.

### Enviá-las para um servidor

**Enviar para um servidor** (desligado no começo) envia as cópias para um dos seus servidores, para que não fiquem só no cartão SD. O Pulka pergunta antes e diz qual é o servidor. Elas são criptografadas no console com uma chave da sua **frase de recuperação**, a mesma dos [backups criptografados do Pulka](servers.md): o servidor não consegue lê-las, mas vê o jogo, a data, o tamanho e o nome do console. A partir daí, depois de cada cópia sai a cópia mais recente de cada jogo e usuário que o servidor não tem, e os saves são copiados sempre que o Pulka abre. Um envio interrompido continua de onde parou. **Sincronizar agora** copia e envia na hora; **Frase de recuperação** mostra as palavras de novo. É preciso um servidor que aceite saves criptografados e o direito a saves na sua conta. Uma conta cheia não apaga nada: o Pulka avisa, e você apaga saves antigos na página web do servidor. Nunca se grava em um save do console. Nos saves de um jogo no servidor, os enviados assim aparecem como **Criptografado** e ali só podem ser apagados.

## Configurações

Sob a fila, e em [`config.json`](../config.md):

- O console nunca entra em repouso sozinho durante os downloads (nada a ajustar). *Preferências › Controles e suspensão › Manter o console acordado* o mantém acordado enquanto o Pulka estiver aberto. Com *Luz dos controles*, a luz HOME de um Joy-Con direito ou de um Pro Controller pulsa durante um download e pisca quando um falhou, até você abrir esta tela; com *Resposta tátil*, o controle vibra quando um download termina ou falha.
- **Partilhar homebrews com a rede** (desativado por padrão): veja [Servidores › Homebrew](servers.md#homebrew).
- **Conexões por download**, de 1 a 8 (4 por padrão): quantos pedaços de um pacote (de 2 a 8 MB cada, conforme a velocidade real e a memória livre do console) são baixados ao mesmo tempo de um servidor de biblioteca. Eles são instalados em ordem, à medida que chegam, e um pedaço interrompido continua de onde parou. Quando a rede ou o servidor não acompanham, o Pulka abre menos conexões e depois volta à sua configuração. Iniciado pelo álbum, abre no máximo duas. Uma instalação a partir de uma URL e o download de um pacote NUP abrem a mesma quantidade e continuam com uma só quando uma solicitação falha.
- **Baixar antecipadamente**: enquanto um pacote é instalado, o próximo ou os dois próximos são baixados para o cartão SD, quando ele tem espaço para eles e para a instalação deles; a instalação deles começa então a partir do arquivo. Cada um ocupa o dobro do seu tamanho no cartão SD até ser instalado (desativado por padrão).
- **Tenho um launcher para pacotes NUP** (desativado por padrão) e **Dividir pacotes NUP grandes em partes** (Automático por padrão): veja *Pacotes NUP* acima.

## Antes da primeira instalação

Os jogos instalados assim precisam de sys-patch ou sigpatches para iniciar. Quando o Pulka não encontra nenhum dos dois no console, ele avisa antes de instalar e pergunta se deve continuar.

Volte ao [README](../../README.md).
