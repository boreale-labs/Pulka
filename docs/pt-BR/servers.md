<!-- translated from docs/servers.md, sha256 5c5f1e98a31f -->
# Servidores de biblioteca

O Pulka instala a partir de um servidor de biblioteca que você mesmo mantém, em um computador ou um NAS, e que fale [Lantern](https://lantern.boreale.dev): ele lê o catálogo do servidor e depois baixa os pacotes dele, cada um conferido com o tamanho e o SHA-256 que o servidor anunciou. Até 16 servidores podem ser guardados, cada um com o seu endereço.

Lantern é o único protocolo que o Pulka fala. Um servidor que fale outro (AeroFoil, Ownfoil, um índice JSON, o do Tinfoil) precisa de uma ponte que o sirva como Lantern: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

O Pulka nunca envia a um servidor o número de série do console, e não diz nada do que há nele sem você concordar (*Compartilhamento com o servidor*, mais abaixo).

## Adicionar um servidor

**Conexões › Servidores Lantern** lista os servidores, cada um com o seu estado, e é lá que se adiciona, conecta, renomeia, move ou remove um. A mesma tela está no PlayGuard: os servidores são os de todos os apps Boréale. **Adicionar um servidor**, em *Início* e no *Catálogo* enquanto não há nenhum, e **Gerenciar este servidor**, no botão **Servidor** do *Catálogo*, também levam até lá.

Para adicionar um:

- **Procurar nesta rede** envia uma requisição de descoberta pela rede do console (porta UDP 47115) e lista os servidores Lantern que respondem.
- **Digitar o endereço**: o endereço do servidor. `https://`, na sua rede ou pela internet; `http://` somente para um servidor da sua rede local, [sem criptografia](#sem-criptografia).

Depois, o Pulka se conecta a ele. A página de um servidor reúne o resto:

- o que o Pulka tem lá: **Minha conta**, **Jogos enviados para cá**, **A lista de desejos da sua conta** e **Sobre este servidor**, cada um exibido quando o servidor oferece;
- [**Serviços**](#serviços): o que fica ativado ou não com este servidor;
- **Conectar**, ou **Conectar novamente**;
- **Nome**, como o Catálogo o mostra;
- **Endereços**: **Nesta rede** e **Pela Internet**, pelo menos um deles, e **Qual endereço**: **Automático** usa o da rede quando o servidor responde nele, senão o da internet; ou sempre um dos dois;
- **Lugar na lista** e **Baixar também de outros**, com dois servidores ou mais;
- **Remover este servidor**, de todos os apps Boréale do console.

## Sem criptografia

Um servidor Lantern em `http://` só é aceito na rede local, nunca na internet, e só com o seu consentimento: recusar, desta vez ou sempre para esse servidor. O cartão dele passa a indicar *Não criptografado*, e na página dele é possível retirar o consentimento. Um servidor pareado em `https://` nunca é chamado em `http://`, e a busca e os convites continuam em `https://`. Quem estiver na sua rede pode ler o que passa, inclusive o código de pareamento, e alterar o que o console baixa e instala.

Um broker MQTT sem TLS também precisa do seu consentimento: a senha trafega sem criptografia e quem a ler pode enviar comandos. Se o broker estiver na internet, cada comando é confirmado no console. Para isso o agente precisa estar atualizado; o Pulka avisa quando ele é antigo demais.

## Vários servidores

Com dois servidores ou mais, o botão **Servidor** do *Catálogo* também diz o que é exibido, e o Pulka guarda essa escolha de uma abertura para outra:

- **Todos os servidores**: um só catálogo para todos. Um jogo que vários servidores têm aparece uma vez, com as atualizações e os DLCs de cada um, e cada pacote vem de um servidor que o tem. O painel ao lado das capas indica os servidores que têm o jogo e o que cada um tem, e avisa quando é exatamente o mesmo arquivo.
- **Por servidor**: uma fileira de capas por servidor, com quantos jogos ele tem e se foi acessado nesta rede ou pela internet. **Ver tudo**, no fim de uma fileira, mostra só esse servidor.
- **Um só servidor**, pelo nome: apenas os jogos dele, com suas seções, mensagens e serviços.

O nome, a imagem, a descrição e a nota de um jogo vêm do primeiro servidor que os tem, e os seguintes completam o que falta. **Lugar na lista**, na página de um servidor, muda essa ordem; ela não escolhe de onde um jogo é baixado. Um servidor que não responde não trava nada: os jogos dos outros estão lá, e o botão, ou a fileira dele, diz por que os dele faltam e permite tentar de novo. **Pedidos** vai para o servidor que você escolher, e o Pulka avisa antes se outro dos seus servidores já tem o jogo. Nenhum servidor fica sabendo que você tem outro, e cada um recebe apenas o próprio acesso.

**Quando um servidor falha durante um download**, o Pulka continua a partir de outro que tenha exatamente o mesmo arquivo, no byte em que parou: nada é baixado duas vezes. O que cada um envia é verificado com as impressões digitais do próprio jogo, e uma parte que não corresponda é pedida de novo a um só servidor. Se nenhum outro servidor tiver esse arquivo, outro pacote da mesma versão é usado, e o que já está instalado fica. O download em andamento, e depois o menu dele, dizem quem falhou e o que veio de cada um. Um servidor com *Baixar também de outros* desativado na página dele fica de fora.

**Quando dois dos seus servidores têm o mesmo arquivo grande** (100 MB ou mais) e listam as partes dele, os dois podem enviá-lo ao mesmo tempo. O Pulka começa com um, mede a velocidade e depois experimenta o outro ao lado: cada conexão pede a próxima parte ao servidor que a entregaria primeiro, e o número de conexões continua sendo o que você escolheu. O segundo só é mantido se o download ficar pelo menos um quinto mais rápido; caso contrário, é deixado em paz, então dois nunca são mais lentos do que um. Se ele parar de responder, pedir para voltar mais tarde ou enviar uma parte errada, o primeiro continua sozinho. Cada servidor só vê o próprio acesso. O download em andamento diz quem o envia. Não há nada para configurar: um servidor com o download a partir de outros desativado também fica de fora.

**Quando um servidor indica outro seu**, um segundo com as mesmas contas (SPEC § 26), o Pulka pergunta uma única vez se deve adicioná-lo também, com o nome, o endereço e o servidor que o indica: logo depois de parear o primeiro, ou pelo sino. Não é preciso digitar nada de novo: o primeiro servidor responde por este console, e o Pulka não dá nada ao outro antes de verificar que é o indicado. Depois de adicionado, é um servidor como os outros: seus jogos continuam de lá quando o primeiro não funciona. Se você recusar, ele não pergunta de novo: **Servidores não adicionados**, abaixo da lista em *Conexões › Servidores Lantern*, guarda o servidor e o adiciona se você mudar de ideia. Se ele mudar de endereço, o Pulka usa o novo sozinho quando ele prova que é o mesmo servidor, e pergunta a você caso contrário.

**Quando um servidor tem espelhos**, cópias dos seus arquivos em outras máquinas que ele indica com cada arquivo (SPEC § 19.7), o Pulka lê primeiro deles, o que o servidor recomenda antes dos outros, passa para outro quando um fica lento e volta ao servidor para o que nenhum fornece. Um espelho nunca vê o seu acesso ao servidor. Quando o servidor dá a impressão digital de cada pedaço de um arquivo (SPEC § 22.1), o Pulka verifica cada pedaço antes de instalar ou gravar, não importa quem o enviou: o que não confere é pedido em outro lugar, só ele. O menu do pacote, nos *Downloads*, diz quanto veio pelos espelhos. Enquanto o servidor faz seu console esperar a vez, um arquivo que os espelhos dele tenham chega deles nesse meio-tempo, e seu lugar fica guardado para os outros.

**Quando o servidor não responde** (desligado ou com a conexão cortada), o Pulka pode continuar com os espelhos dele se o servidor permitir (SPEC § 27). Enquanto responde, ele dá a este console um passe, válido até uma data que ele escolhe e renovado com o tempo, que abre os arquivos a que a sua conta tem direito. O Pulka o guarda com o catálogo. Quando o servidor se cala, um download em andamento continua pelos espelhos no ponto em que estava, o *Catálogo* mostra os jogos do servidor como estavam e avisa, e o Pulka volta ao servidor assim que ele responde. Seu acesso nunca é enviado a um espelho e tudo o que chega é verificado. Um servidor em manutenção, ou que recusa este console, não é contornado. *Conexões › Quando um servidor não responde* desativa isso e diz, para cada servidor, até quando é possível. Um arquivo com mais de 16 MB cujos pedaços o servidor não lista espera pelo servidor.

**A partir de um console próximo.** Um servidor também pode deixar que seus consoles deem uns aos outros os jogos que instalaram (SPEC § 27.4). *Conexões › Quando um servidor não responde › Dar meus jogos instalados* faz deste console um que dá: aos consoles da sua conta, ou a todos os do servidor. O Pulka relê o jogo instalado e o entrega como o servidor o tinha, cada pedaço verificado antes de sair: somente na sua rede local, somente enquanto o Pulka estiver aberto, somente a um console que mostre o passe do servidor, e não abaixo de 20% de bateria, exceto carregando. *Pegar dos consoles próximos* faz com que este console peça a eles o que o servidor não dá mais; só é consultado um console com um cartão assinado pelo servidor, e tudo o que chega é verificado. As duas opções ficam desativadas até você ativá-las. Os jogos instalados antes desta versão, e os que o console não consegue recompor de forma idêntica (pacotes compactados, a maioria das imagens de cartão de jogo), não são dados.

**Sem nenhum roteador.** *Conexão direta, sem roteador* (desativada até você ativar) acrescenta *Conectar dois consoles* na mesma tela. Com os consoles lado a lado, aperte *Dar jogos* em um e *Receber jogos* no outro: eles se conectam por rádio, mostram o mesmo código e o que recebe pega do outro o que está nos downloads. Coloque antes os jogos nos downloads: o catálogo continua visível sem o servidor. Valem os mesmos direitos de um console próximo e cada parte é conferida. Os dois saem do Wi-Fi e voltam depois. Nunca abre se o controle dos pais restringir a comunicação. Ainda não testada em consoles.

| Dois servidores ao mesmo tempo | Servidor desligado, pelos espelhos |
|---|---|
| ![Dois servidores ao mesmo tempo](../../images/screenshots/together.png) | ![Servidor desligado, pelos espelhos](../../images/screenshots/away.png) |

| Quando um servidor não responde | Conectar dois consoles |
|---|---|
| ![Quando um servidor não responde](../../images/screenshots/nearby.png) | ![Conectar dois consoles](../../images/screenshots/link.png) |

## Pareamento

Um servidor deixa um console entrar depois que uma pessoa concorda do lado do servidor:

1. O Pulka mostra um QR code, o endereço do servidor e um código, com a impressão digital da chave do servidor quando o certificado é próprio.
2. Escaneie o QR code com um celular, ou abra o endereço e digite o código lá. Entre, confira se o código (e a chave) é o mesmo nas duas telas e deixe este console entrar.
3. O Pulka é avisado e guarda o que o servidor lhe deu: um token, ligado a uma chave que este console criou só para este servidor. Cada requisição é assinada com essa chave, então uma cópia só do token não abre nada.

**Nome deste console**, na mesma tela, é o nome com que o servidor o mostra na lista: mude-o ali antes de aprovar. Nenhuma senha é digitada no console.

**Tenho um código de convite** dispensa o celular: digite o código que você recebeu da pessoa que cuida do servidor. Quando o servidor tem um certificado próprio, compare antes a chave mostrada com a dele: o convite só é enviado ao servidor que tem essa chave.

O token e a chave ficam em `sd:/config/boreale/lantern.json`, selados para este console (criptografados e autenticados com chaves derivadas das do próprio console): uma cópia do cartão SD não abre nada em outro lugar. *Sair*, em *Minha conta*, pede ao servidor que retire o acesso deste console e depois os apaga, seja qual for a resposta; excluir o servidor ou mudar o endereço dele faz o mesmo. Quando não dá para alcançar o servidor, o Pulka avisa: este console continua na lista de dispositivos dele até você removê-lo de lá.

**Sessão encerrada.** Quando o servidor deixa de aceitar este console (porque ele foi retirado da lista de dispositivos, por exemplo), o Pulka diz que sua sessão foi encerrada e oferece entrar de novo. O nome, os endereços e as configurações do servidor continuam.

## Sua conta no servidor

**Minha conta**, no botão **Servidor** do *Catálogo* quando o servidor tem contas, ou na página do servidor, mostra o que o servidor diz de você: seu nome lá e o que você pode fazer, seus dispositivos e sua atividade recente, que você pode apagar. A página de conta do servidor abre no seu celular com um código QR, e **Sair** também fica lá. **Sobre este servidor**, na página do servidor, mostra o endereço do servidor, o software, a chave e o que ele diz de si mesmo. **Sincronizar**, no mesmo lugar, lê de novo o catálogo e as mensagens deste servidor e envia o que estiver pendente: o que você aceitou compartilhar e o backup do dia.

**Mensagens**, no mesmo botão quando o servidor as aceita, serve para escrever a quem o administra e ler as respostas e os anúncios. O sino avisa quando há alguma não lida. Uma mensagem pode trazer uma imagem e até três botões: um jogo ou um homebrew do servidor, uma tela do Pulka, uma resposta para enviar, um link mostrado como código QR. Nada se abre até você pressionar um deles, nenhum botão instala algo sozinho, e aquele para o qual o Pulka não tem nada não aparece. O Pulka procura novas mensagens ao iniciar, depois a cada cinco minutos, e a cada 45 segundos enquanto a tela delas está aberta. Uma mensagem também pode aparecer como aviso breve ou como faixa no topo de *Início*, ou em tela cheia ao iniciar o Pulka se você permitir para esse servidor; nunca sobre outra tela ou um jogo, nem durante uma instalação. *Configurações das mensagens*, na tela delas, decide tudo isso servidor por servidor, para todos os apps Boréale, e o servidor só fica sabendo quais você viu se você concordar. Uma mensagem que não pôde ser enviada fica na tela com o motivo, para enviar de novo ou alterar; remover uma a tira só da sua visão. Se este console ainda não pode lê-las, o sino e a tela oferecem **Entrar de novo**. *Minha conta* também fica nas *Conexões*, depois de entrar.

**Sessão iniciada antes.** Ao entrar, o Pulka pede ao servidor o catálogo, os cheats, os saves, os pedidos, a conta e as mensagens; o servidor concede o que tem e o que você aceita. O Pulka também pede para guardar lá os próprios backups criptografados (abaixo). Um acesso não ganha direitos depois. Um console que entrou antes de o Pulka pedir a conta continua funcionando como antes, e o sino oferece **Entrar de novo** para vê-la; se você não fizer isso, nada mais muda. Depois de entrar de novo, o acesso antigo é retirado do servidor. O mesmo vale para os backups: um console que entrou antes de o Pulka pedir por eles entra de novo uma única vez.

## Um acesso suspenso

Quem administra um servidor pode suspender o acesso de um console. As telas do Pulka desse servidor então dizem isso, com o que fica fechado enquanto isso e a quem perguntar, e não oferecem um novo login, que não mudaria nada. O aviso some sozinho quando a suspensão é retirada. O código de login na tela é mantido enquanto valer: se você sair da tela e abrir de novo, ela mostra o mesmo.

Se ela informou o motivo e a data de término, as telas também os mostram, e as mensagens dela continuam abertas, para ler e responder, se o servidor as mantiver abertas. O console guarda a chave de dispositivo de um servidor depois de sair e a envia de novo em um novo pareamento, para que a suspensão não seja retirada dessa forma.

## Serviços

A página de um servidor lista o que ele pode fazer com este console; cada linha diz **Ativado**, **Desativado**, **Proposto pelo servidor** ou **Obrigatório**:

- **Backups criptografados**: os do Pulka. Só um servidor por vez os guarda: ativá-los em outro os move para lá.
- **Dados salvos dos jogos**: os dados salvos que você envia a esse servidor. O Pulka pergunta uma vez, citando o servidor, antes de o primeiro sair. Com o serviço ativado, **Gerenciar** envia as cópias sozinho e abre os dados que o servidor guarda; **Desativar** deixa de enviar. Um servidor pode não aceitar dados novos: os que ele tem continuam disponíveis.
- **Compartilhamento com o servidor**: o que você aceitou informar a ele.
- **Mensagens**: o que o servidor pode saber das mensagens que você viu. As mensagens são lidas em **Minha conta**.

Um servidor pode exigir os backups ou os dados salvos: ele avisa antes de pedir um código de acesso, e um console já conectado nunca é bloqueado. Desativar um serviço aceito como obrigatório avisa antes: o Pulka deixa de usar esse servidor até ele ser reativado.

Na mesma página há uma chave para cada família que o servidor oferece: **Jogos**, **Fichas e imagens dos jogos**, **Homebrew**, **Trapaças**, **Pedidos de jogos**, **Jogos deixados para este console**, **Desejos e jogos seguidos**, **Classificações**, **Espelhos e consoles próximos**, **Continuar sem o servidor** e **Servidores parceiros**. No começo todas ficam ligadas. Se você desligar uma, o Pulka não a pede mais ao servidor nem a mostra, sem apagar nada do cartão. Desligar **Jogos deixados para este console** também pede ao servidor que não envie nenhum. Com um servidor sem biblioteca de jogos, o *Catálogo* diz isso em vez de mostrar uma lista vazia.

## Backups criptografados do Pulka

Quando o servidor oferece isso e quem o administra ativou, **Backups criptografados** (*Conexões*, ou a página do servidor) guarda lá uma cópia do Pulka: as configurações, a sua lista de desejos e os jogos que você não quer que sejam sugeridos. Ela é criptografada no console antes de sair: o servidor não consegue ler. Nunca inclui os seus servidores nem os acessos deles, nenhuma chave, nem os endereços que você digitou (bases de títulos, servidores de hora).

Na primeira vez, o Pulka pede o seu acordo e mostra uma **frase de recuperação** para anotar no papel; três dos grupos dela são pedidos de novo. Sem ela, e sem um console que ainda a tenha, ninguém consegue abrir esses backups. É a mesma para todos os homebrews Boréale do console: se o PlayGuard já tiver uma, não há nada novo para anotar. Depois sai no máximo um por dia, ao iniciar o Pulka quando algo mudou, ou na hora com *Fazer backup agora*. O sino avisa se o servidor recusar um. Com o agente instalado (Switch 1), o agente termina um backup que ainda está saindo quando o Pulka é fechado, e a tela diz quando você pode fechá-lo. O que não conseguiu sair espera em *Meus backups*, com *Enviar agora*; na próxima abertura, o Pulka diz se o agente o enviou, e ele desiste depois de três dias. É preciso um servidor cujo certificado seja garantido por uma autoridade pública, não um cuja chave tenha sido fixada.

A tela informa o maior backup que o servidor aceita e quantos ele guarda por console. Enquanto um está sendo enviado, ela mostra a etapa, o que já saiu do console e o que ele contém (as configurações, a lista de desejos, os jogos para não sugerir, cada um com o seu tamanho). Você pode sair da tela: o envio continua enquanto o Pulka estiver aberto, e um segundo não começa. Fechar o Pulka interrompe o envio. *Ver o conteúdo*, em um backup já existente, mostra a mesma lista para ele.

*O que meus backups contêm*, nessa tela, escolhe o que entra: as configurações, a lista de desejos, os jogos para não sugerir (os três no começo, ao menos um). Uma lista vazia fica de fora. Quando uma parte escolhida não pode ser lida, nenhum backup é enviado e o sino avisa, para que os incompletos nunca tomem o lugar dos completos. Restaurar muda só o que o backup contém; o resto continua no console como está. Um servidor pode pedir para saber que tipos de dados um backup contém, com a versão do Pulka, nunca o conteúdo: ele só fica sabendo se você aceitar, e um servidor que exige isso não recebe backups novos sem isso.

Restaurar um substitui as configurações do Pulka, a lista de desejos e os jogos para não sugerir; os servidores ficam como estão. Um backup que não abre por inteiro, ou feito por um Pulka mais recente, não muda nada. Em outro console, a frase de recuperação abre os backups. *Parar os backups* pergunta se você quer manter ou apagar os do servidor. Se o backup tiver dois tipos de dados ou mais, ao restaurá-lo é perguntado antes quais recuperar, e só esses são baixados.

## Compartilhamento com o servidor

Quando quem administra o servidor pergunta o que há no seu console, uma única tela diz isso depois de você entrar, ou ao abrir o Pulka: o que o console enviaria, o que o servidor faz com isso e por quanto tempo, e depois **Ativar tudo**, **Escolher** ou **Não, obrigado**. Nada sai antes de você concordar, e com um servidor que não pergunta nada é proposto. O Pulka pode dizer o sistema (a versão, o modelo do console, o Atmosphère e o agente Boréale), os jogos, atualizações e conteúdos adicionais instalados com as versões, os homebrews do cartão SD pelo nome e pela versão que dão a si mesmos, e quais mensagens você viu. Quando o servidor pede, o Pulka também pode dizer a que velocidade foram seus downloads desse servidor em 4 semanas: quantos, a velocidade habitual, o que os deixou lentos, Wi-Fi e o sinal ou cabo, memória do console ou cartão SD. Nunca o jogo nem o dia, e nenhum servidor recebe os números de outro. Eles só são guardados no cartão SD depois que você concorda, e apagados se você mudar de ideia; **Ver as velocidades enviadas**, na mesma tela, mostra exatamente o que sai. Nunca o número de série, quem joga, quando nem por quanto tempo, o nome de um arquivo ou o espaço livre. O servidor conhece o console pelo nome que você deu ao entrar e por um identificador sorteado só para aquele servidor. Guardar um histórico do console e contar seus jogos nos rankings têm cada um a sua linha: *Escolher* deixa de fora o que você não quer.

Depois, o Pulka envia isso uma vez por dia, no máximo, e após uma mudança; nunca sozinho enquanto um jogo está aberto. **Compartilhamento com o servidor** (*Conexões*, ou a página do servidor) mostra o que está ativo e para uma coisa ou tudo: o que você desliga é apagado do servidor. Sair da conta, excluir o servidor ou mudar o endereço também apaga tudo lá, e mantém seus backups criptografados. Se nessa hora o servidor não puder ser acessado, o Pulka avisa: remova este console da sua conta lá, e o que ele compartilhava vai junto.

Um servidor pode **exigir** parte disso e **propor** outras linhas. Antes de dar um código de login, uma tela mostra o que ele pede: as linhas exigidas ficam travadas, as propostas começam ligadas e nada é enviado até você escolher. Se recusar, nada é enviado, nem mesmo a recusa, e nenhum código é pedido. Um servidor em que você já tinha entrado e que passa a exigir algo avisa, na hora ou a partir da data informada. Até você aceitar, o *Catálogo* diz *Aguardando sua permissão*; depois de uma recusa, o Pulka não o chama mais e não conta isso como falha. **Ver o que ele pede**, no *Catálogo*, traz a pergunta de volta quando quiser. Desligar depois uma linha exigida avisa antes. Uma versão anterior do Pulka não consegue entrar em um servidor que exige algo. Um download, cheats, saves, um pedido ou um homebrew pedidos a um servidor assim dizem o mesmo e levam a essa tela: assim que você aceitar, o que pediu continua. Enquanto isso, um download fica na fila, ou pega o arquivo de outro dos seus servidores que o tenha, e nenhuma tela se abre sozinha por causa dele.

## Jogos enviados para este console

Pela sua conta no servidor, ou por outro app que tenha permissão, você pode enviar um jogo para este console em vez de procurá-lo aqui. **Jogos enviados para cá**, que abre pelo sino, pela primeira lista do *Início* ou em *Conexões*, mostra o que chegou: cada jogo com sua capa, quem enviou, o tamanho com atualizações e conteúdos adicionais, e o espaço que resta no cartão SD. Também pode começar no Atlas, na página de um jogo: [o guia do Bridge](https://bridge.lantern.boreale.dev/pt-br/send/?utm_source=github&utm_medium=docs) mostra os passos, do Atlas ao console.

- **Baixar** o adiciona aos *Downloads*, como qualquer jogo do *Catálogo*.
- **Não, obrigado** o recusa: ele sai da lista.
- Se não houver espaço suficiente, o jogo diz quanto falta: libere espaço ou recuse-o.

**Quando um jogo é enviado** (abaixo dos jogos, ou **Jogos enviados para cá** na página do servidor) é escolhido servidor por servidor, só para este console: **Perguntar antes**, como no início; **Baixar na hora**, exceto um jogo que precise da sua resposta, por exemplo por ser feito para um sistema mais novo; ou **Não aceitar nenhum**, que também recusa os que esperam. Com um limite de idade na conta, o Pulka sempre pergunta antes.

O Pulka verifica ao iniciar, e depois a cada minuto enquanto está aberto. O servidor fica sabendo o que acontece com cada jogo enviado, e nada mais: visto, baixando, instalado, recusado, ou com falha e por quê. Uma resposta dada quando o servidor está fora de alcance fica no cartão SD e é informada depois; um download interrompido continua de onde parou. Um console que entrou na conta antes de o Pulka poder receber jogos entra de novo uma única vez: o sino oferece isso.

## Uma só lista de desejos com a sua conta

Em um servidor que ofereça isso, sua lista de desejos do Pulka e a da sua conta viram uma só: um jogo desejado na página do servidor, no Atlas ou em outro console aparece aqui, e vice-versa. O Pulka pergunta antes, para cada servidor, no sino e em *Conexões*:

- **Ter uma só lista**: as duas listas são reunidas e, depois, um jogo adicionado ou removido de um lado também é do outro.
- **Manter neste console**: nada é enviado e nada é lido.

**A lista de desejos da sua conta**, que abre pelo último bloco da lista de desejos do *Início* ou em *Conexões*, mostra a lista inteira, primeiro os jogos que seus servidores têm; Ⓐ abre um jogo, Ⓧ o remove. Um jogo que nenhum servidor tem ainda continua nela, e o sino avisa quando um servidor o tiver.

Só os jogos que você deseja são enviados, nunca o que está instalado. O que você muda enquanto o servidor está inacessível fica no cartão SD e é informado depois. **Parar de compartilhar** deixa a cada lado os seus jogos; **Parar e apagar do servidor** encerra também nos seus outros dispositivos. Se a lista foi apagada no servidor, este console mantém a dele e pergunta antes de enviá-la de novo. Um console conectado antes de o Pulka saber fazer isso entra de novo uma única vez: o sino oferece.

## O que um servidor oferece

O catálogo são as seções do servidor e os jogos dele, com os tamanhos e as versões, e a mensagem do dia. Quando o servidor guarda fichas de títulos, o Pulka pede as dos 300 primeiros jogos: a editora, a data, os gêneros e o ícone deles completam o que a Nlib API não sabe (um jogo para o qual ela não tem página, ou sem rede), e o ícone aparece em *Downloads*. A página do jogo usa também a imagem larga da ficha como faixa, o texto curto dela como introdução (o da Nlib API substitui quando existe), as classificações etárias e, quando o servidor informa, o nome da versão ao lado do número e o espaço que o jogo ocupa depois de instalado. Um servidor oferece mais ou menos que isso, e o Pulka mostra o que ele oferece. Depois que o catálogo é lido, o botão **Servidor** dele no *Catálogo* ganha até três linhas a mais, e a ficha de um jogo até duas (no *Catálogo*, e na *Biblioteca* para um jogo daquele servidor):

A página de um jogo também mostra o que a ficha do servidor diz a mais, quando ele tem: as notas da crítica e dos jogadores, a popularidade (com a alta da semana), os jogos mais parecidos que o servidor pode entregar, outras lojas onde é vendido, a descrição longa e as capturas quando a Nlib API não tem, e de quem é cada texto e imagem. Um resumo da Wikipédia sempre mostra o seu crédito: a licença (CC BY-SA 4.0) e a página. Ⓐ em uma loja ou fonte mostra o endereço como código QR para um celular; fora isso, nada é aberto nem enviado. A ficha é relida sempre que uma página é aberta.

- **Cheats**: os cheats do servidor, por jogo e build. **Instalar** grava o arquivo de uma build onde o Atmosphère o procura, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Instalar todas as builds** grava todas, e o Atmosphère carrega a que corresponde à versão do jogo. Os códigos de uma build podem ser mostrados, e um arquivo removido.
- **Cópias dos saves**: os saves de um usuário (escolhido primeiro quando o console tem vários) e as cópias deles no servidor. **Fazer agora uma cópia deste save** envia o save do jogo, com uma nota para distingui-lo; **Restaurar neste console** substitui o save por uma cópia. O save substituído é guardado antes no cartão SD, em `sd:/config/boreale/pulka/saves/<title id>/`, e recolocado se algo der errado. Um jogo precisa ter sido jogado uma vez no console para ter um save onde restaurar. Nada é gravado antes de essa cópia ser relida, e o que foi gravado também é relido. Não dá para restaurar um save em um Switch 2 (a escrita não foi comprovada nele), nem com um jogo aberto.
- **Pedidos**: os jogos que você pediu ao servidor e como cada um está: *Aguardando*, *Agora no servidor* ou *Recusado*. Quando quem cuida do servidor diz por que recusou um pedido, as palavras dessa pessoa vêm em seguida; pressione a linha para ler tudo. **Pedir um jogo** encontra um pelo nome nos bancos de dados de títulos, ou pelo title id.

O que uma pessoa pode fazer depende dos escopos que o servidor deu a este console quando ele foi pareado.

## Homebrew

Ao lado dos homebrews dos servidores, o Catálogo lista os do Bivouac e os das fontes que você adicionar: veja [Fontes de homebrew](homebrew-sources.md).

O *Catálogo* lista os homebrews que um servidor oferece para o console (SPEC § 8) quando o botão *Mostrar* dele diz *Homebrew*: o nome, a versão e o autor, e se o console o tem ou uma atualização. A *Biblioteca* mostra, com o mesmo botão, os homebrews que o console tem, e *Início* ganha um bloco com quantos têm uma atualização (também contados no selo de Início). **Instalar** busca o pacote inteiro, confere o tamanho e o SHA-256 com o que o servidor anunciou e o grava onde o perfil do Switch indica: um único `.nro` em `sd:/switch/<id>/<id>.nro`, um overlay em `sd:/switch/.overlays/`, um arquivo compactado extraído na própria pasta. Cada arquivo de um arquivo compactado é conferido com o manifesto do pacote antes de qualquer um ser movido para o lugar. Um pacote que grava fora das próprias pastas (em `sd:/atmosphere/`, por exemplo) mostra cada caminho antes e só é instalado se você concordar. Uma **atualização** de um arquivo único reaproveita o que a cópia que já está no cartão SD contém: quando o pacote oferece um índice de blocos (SPEC § 22), só os blocos que diferem são baixados, cada um conferido, e o arquivo inteiro é conferido no fim (um servidor sem índice, ou um índice que não bate, entrega o arquivo inteiro como antes). Quando o servidor oferece peers (SPEC § 19), o console pergunta primeiro, no máximo uma vez por minuto, aos outros consoles pareados da rede se algum já tem o pacote: o que um peer entrega é conferido bloco a bloco e como um todo, como qualquer download, com uma autorização que nomeia só este arquivo e nada das credenciais do servidor, e um peer que não o tem ou falha é deixado de lado (veja abaixo o caminho inverso). Quando a instalação termina, a mensagem diz de onde o pacote veio: o peer que o entregou, ou quão pouco dele uma atualização precisou baixar. Uma **atualização** também remove os arquivos que a nova versão não traz mais; **Remover** exclui o que o homebrew gravou e as pastas que ele deixou vazias. Um **port** (um motor reconstruído para rodar um jogo, SPEC § 8.6) precisa de arquivos da sua própria cópia do jogo: o menu do port tem **Verificar os dados do jogo**, que procura cada arquivo exigido onde a entrada indica (em `sd:/switch/<port>/`, por exemplo), o lê e diz quais faltam, cada um com onde encontrá-lo na sua cópia, ou se um arquivo só foi encontrado e não verificado. Nada do jogo é baixado em momento algum. Uma entrada cuja pasta de dados fica fora dos lugares que o perfil do Switch permite para ports não é listada. O que está instalado fica em `sd:/config/boreale/pulka/homebrew.json`. Com *Downloads › Partilhar homebrews com a rede* ativado (ele fica desativado até você ativá-lo), este console também entrega os arquivos de homebrew que instalou inteiros a partir de um servidor aos outros consoles pareados da mesma rede privada (SPEC § 19.4): ele responde às buscas deles por peers e só entrega um arquivo a uma requisição que traga uma autorização de curta duração do servidor que ela nomeia, para aquele arquivo apenas, e só a endereços da sua própria rede, um download por vez. Ele nunca entrega um save, uma chave, um jogo nem uma configuração. O que ele guarda está listado em `sd:/config/boreale/pulka/peers.json`.

**Confiar em outro console.** Quando outro console da sua rede tem o arquivo que você instala, o Pulka pergunta antes de pegar algo dele (SPEC § 19.6): **Recusar** (a opção padrão, e o que B faz: o arquivo vem do servidor), **Confiar uma vez** (só esta instalação) ou **Confiar sempre (fixar)** (de agora em diante, sem perguntar). Ele mostra a impressão digital do certificado com que o outro console responde: compare-a com *Impressão digital deste console*, em *Conexões › Troca com outros consoles* daquele console. Se um console fixado mostrar outro certificado, ou deixar de criptografar a conexão, a pergunta volta, com o motivo. Um que não diz quem é pode ser usado uma vez, nunca fixado. Os consoles fixados ficam em *Conexões › Troca com outros consoles › Consoles confiáveis*, onde você pode esquecer um. Um console que compartilha seus arquivos faz isso por HTTPS, com uma chave criada nele e guardada selada no cartão SD, então a impressão digital continua a mesma.

**Controle dos pais.** Quando o controle dos pais do console restringe a comunicação com outros usuários, o Pulka recusa essa troca nos dois sentidos: não responde às buscas de outro console, não dá nada a ele, não procura nenhum e não pega nada de nenhum, nem de um console fixado. *Conexões › Troca com outros consoles* e o fim de uma instalação avisam. A troca volta sozinha enquanto as restrições estiverem suspensas com o PIN do console, ou assim que esta for desativada. Se o controle dos pais não puder ser lido, a troca também é recusada. Seu próprio servidor de biblioteca não é outra pessoa: as instalações a partir dele, os dados salvos nele e a busca por ele na rede não mudam. O Pulka só lê essa configuração: nunca a altera nem pede o PIN.

**Feito para o Switch 1 ou o Switch 2.** Os dois consoles usam arquivos `.nro`, e um feito para o outro console pode não funcionar. Antes de baixar um homebrew, do servidor ou de outro console, o Pulka lê o início do programa: as ferramentas do Switch 2 marcam ali o que geram. Em um Switch 1, um homebrew marcado para o Switch 2 é recusado. Em um Switch 2, o Pulka avisa se ele não estiver marcado para o console, e você pode instalá-lo mesmo assim. Quando o servidor também tem o mesmo homebrew (mesmo nome, mesmo autor) para o seu console, o Pulka oferece esse no lugar. Os programas de um arquivo compactado são verificados depois de baixado, antes que qualquer arquivo seja colocado no lugar. Quando nada diz para qual console ele é, o Pulka avisa e não tenta adivinhar. Em um Switch 2, o homebrew que um servidor oferece só para o Switch 1 fica oculto: *Preferências › Mostrar homebrew do Switch 1* volta a mostrá-lo, no fim da lista e com o mesmo aviso. O que já está no cartão SD continua listado. Em um Switch 1, não aparece o que é oferecido só para o Switch 2.

**Um pacote para um sistema mais novo.** Quando o servidor diz que um pacote precisa de um sistema mais novo que o do console, o Pulka avisa antes do download, com as duas versões, e você pode baixar mesmo assim. Ele só recusa quando o próprio pacote declara essa versão. Uma versão ilegível é ignorada.

## Downloads

Um pacote é instalado à medida que chega: o instalador pede ao servidor os intervalos de que precisa, cada um uma requisição assinada do cliente do SDK, então a instalação continua enquanto o pacote é baixado e não ocupa espaço além dele mesmo. O conteúdo é conferido pelo instalador à medida que o lê; o SHA-256 do arquivo inteiro só é conferido para um pacote baixado antecipadamente, que o cliente grava no cartão SD (um download interrompido retoma de onde parou, com o arquivo conferido de novo antes) e que é instalado a partir desse arquivo quando está inteiro.

## Um servidor em manutenção

Quem cuida de um servidor pode colocá-lo em manutenção por um tempo (SPEC § 4.4). Nada está quebrado então: o Pulka diz *Em manutenção*, até quando se o servidor informar um horário, e as palavras deixadas pelo operador. O *Catálogo* fica como foi lido da última vez. O que você pedir enquanto isso espera nos *Downloads* com os que estavam em andamento, e tudo continua sozinho, de onde parou, quando o servidor volta. Se outro dos seus servidores tiver o mesmo arquivo, o Pulka o pega de lá, e o que vem dos outros servidores não espera. Uma manutenção prevista é anunciada no menu do servidor e nas notificações, com um lembrete quinze minutos antes. **Tentar de novo** pergunta ao servidor na hora.

## Certificados

Toda conexão é HTTPS com o certificado verificado; nenhuma configuração desativa a verificação.

- Um servidor com um certificado de uma autoridade conhecida (Let's Encrypt, por exemplo) é aceito como está.
- Um servidor **na sua rede** com um certificado próprio: o pareamento mostra a impressão digital da chave dele, ao lado do código. Compare-a com a que o servidor mostra; depois de pareado, o servidor só é aceito com essa chave (fixada).
- Reinstalado, ou com um certificado novo, o servidor mostra outra chave: o Pulka a recusa. Escolha **Minha conta** na página do servidor, depois **Sair**, e entre de novo, depois de comparar a nova chave.

## Onde os servidores ficam guardados

`sd:/config/boreale/servers.json`: o nome, os endereços e o `uid` de cada servidor. As credenciais dele ficam em `lantern.json`, por esse `uid`.

Os servidores são de todos os apps Boréale do console: o que é adicionado, conectado, alterado ou excluído no Pulka vale também no PlayGuard, e vice-versa, com um único acesso por servidor que tem os direitos dos dois. Por isso o servidor lista o console uma só vez, como *Boréale* e quatro caracteres se você não der um nome. O que você aceita enviar continua sendo de cada app. Sair em um sai nos dois. Um app ainda não atualizado mantém a própria lista até ser atualizado.

Volte ao [README](../../README.md).
