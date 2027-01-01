<!-- translated from docs/servers.md, sha256 5c5f1e98a31f -->
# Servidores de biblioteca

O Pulka instala a partir de um servidor de biblioteca que você próprio gere, num computador ou num NAS, e que fale [Lantern](https://lantern.boreale.dev): lê o catálogo do servidor e depois descarrega dele os pacotes, cada um verificado em função do tamanho e do SHA-256 que o servidor anunciou. Podem ser guardados até 16 servidores, cada um com o seu endereço.

O Lantern é o único protocolo que o Pulka fala. Um servidor que fale outro (AeroFoil, Ownfoil, um índice JSON, o do Tinfoil) precisa de uma ponte que o sirva como Lantern: o [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

O Pulka nunca envia a um servidor o número de série da consola, e não diz nada do que lá está sem o seu acordo (*Partilha com o servidor*, mais abaixo).

## Adicionar um servidor

**Ligações › Servidores Lantern** lista-os, cada um com o seu estado, e é lá que se adiciona um, se inicia sessão, se muda o nome, se move ou se remove. O mesmo ecrã está no PlayGuard: os servidores são os de todas as apps Boréale. **Adicionar um servidor**, em *Início* e no *Catálogo* enquanto não há nenhum, e **Gerir este servidor**, no seletor **Servidor** do *Catálogo*, também levam lá.

Para adicionar um:

- **Procurar nesta rede** envia um pedido de descoberta na rede da consola (porta UDP 47115) e lista os servidores Lantern que respondem.
- **Escrever o endereço**: o endereço do servidor. `https://`, na sua rede ou pela Internet; `http://` só para um servidor da sua rede local, [sem encriptação](#sem-encriptação).

Depois, o Pulka inicia sessão nele. A página de um servidor reúne o resto:

- o que o Pulka tem lá: **A minha conta**, **Jogos enviados para aqui**, **A lista de desejos da sua conta** e **Acerca deste servidor**, cada um mostrado quando o servidor o oferece;
- [**Serviços**](#serviços): o que fica ativado ou não com este servidor;
- **Iniciar sessão**, ou **Iniciar sessão de novo**;
- **Nome**, tal como o Catálogo o mostra;
- **Endereços**: **Nesta rede** e **Pela Internet**, pelo menos um deles, e **Que endereço**: **Automático** usa o da rede quando o servidor responde lá, senão o da Internet; ou sempre um dos dois;
- **Lugar na lista** e **Transferir também de outros**, com dois servidores ou mais;
- **Remover este servidor**, de todas as apps Boréale da consola.

## Sem encriptação

Um servidor Lantern em `http://` só é aceite na rede local, nunca na Internet, e só com o seu acordo: recusar, desta vez ou sempre para esse servidor. O respetivo cartão indica então *Não encriptado*, e na sua página pode retirar o acordo. Um servidor emparelhado em `https://` nunca é contactado em `http://`, e a procura e os convites continuam em `https://`. Quem estiver na sua rede pode ler o que passa, incluindo o código de emparelhamento, e alterar o que a consola transfere e instala.

Um broker MQTT sem TLS também precisa do seu acordo: a palavra-passe passa sem encriptação e quem a ler pode enviar ordens. Se o broker estiver na Internet, cada ordem é confirmada na consola. Para isso o agente tem de estar atualizado; o Pulka avisa quando é demasiado antigo.

## Vários servidores

Com dois servidores ou mais, o seletor **Servidor** do *Catálogo* diz também o que é apresentado, e o Pulka guarda essa escolha de um arranque para o outro:

- **Todos os servidores**: um só catálogo para todos. Um jogo que vários servidores têm aparece uma vez, com as atualizações e os DLC de cada um, e cada pacote vem de um servidor que o tem. O painel ao lado das capas indica os servidores que têm o jogo e o que cada um tem, e diz quando é exatamente o mesmo ficheiro.
- **Por servidor**: uma fila de capas por servidor, com o número de jogos e se foi contactado nesta rede ou pela Internet. **Ver tudo**, no fim de uma fila, mostra só esse servidor.
- **Um só servidor**, pelo nome: apenas os seus jogos, com as suas secções, mensagens e serviços.

O nome, a imagem, a descrição e a nota de um jogo vêm do primeiro servidor que os tem, e os seguintes completam o que falta. **Lugar na lista**, na página de um servidor, muda essa ordem; não escolhe de onde um jogo é transferido. Um servidor que não responde não bloqueia nada: os jogos dos outros estão lá, e o seletor, ou a sua fila, diz porque faltam os dele e permite tentar de novo. **Pedidos** dirige-se ao servidor que escolher, e o Pulka diz-lhe primeiro se outro dos seus servidores já tem o jogo. Nenhum servidor fica a saber que tem outro, e cada um recebe apenas o seu próprio acesso.

**Quando um servidor falha durante uma transferência**, o Pulka continua a partir de outro que tenha exatamente o mesmo ficheiro, no byte onde parou: nada é transferido duas vezes. O que cada um dá é verificado com as impressões digitais do próprio jogo, e uma parte que não corresponda é pedida de novo a um só servidor. Se nenhum outro servidor tiver esse ficheiro, é usado outro pacote da mesma versão, e o que já está instalado fica. A transferência em curso, e depois o seu menu, dizem quem falhou e o que veio de cada um. Um servidor com *Transferir também de outros* desligado na sua página fica de fora.

**Quando dois dos seus servidores têm o mesmo ficheiro grande** (100 MB ou mais) e listam as suas partes, ambos podem enviá-lo ao mesmo tempo. O Pulka começa com um, mede-o e depois experimenta o outro ao lado: cada ligação pede a parte seguinte ao servidor que a daria primeiro, e o número de ligações continua a ser o que escolheu. O segundo só é mantido se a transferência ficar pelo menos um quinto mais rápida; caso contrário, é deixado em paz, pelo que dois nunca são mais lentos do que um. Se deixar de responder, pedir para voltar mais tarde ou enviar uma parte errada, o primeiro continua sozinho. Cada servidor só vê o seu próprio acesso. A transferência em curso diz quem a envia. Não há nada para configurar: um servidor com a transferência a partir de outros desligada também fica de fora.

**Quando um servidor indica outro seu**, um segundo com as mesmas contas (SPEC § 26), o Pulka pergunta uma só vez se deve adicioná-lo também, com o nome, o endereço e o servidor que o indica: logo após emparelhar o primeiro, ou a partir do sino. Não há nada para voltar a escrever: o primeiro servidor responde por esta consola, e o Pulka não dá nada ao outro antes de verificar que é o indicado. Depois de adicionado, é um servidor como os outros: os seus jogos continuam a partir daí quando o primeiro não funciona. Se recusar, não volta a perguntar: **Servidores não adicionados**, por baixo da lista em *Ligações › Servidores Lantern*, guarda-o e adiciona-o se mudar de ideias. Se mudar de endereço, o Pulka usa o novo por si quando ele prova que é o mesmo servidor, e caso contrário pergunta-lhe.

**Quando um servidor tem espelhos**, cópias dos seus ficheiros noutras máquinas que indica com cada ficheiro (SPEC § 19.7), o Pulka lê primeiro deles, o que o servidor recomenda antes dos outros, passa a outro quando um abranda e volta ao servidor para o que nenhum dá. Um espelho nunca vê o seu acesso ao servidor. Quando o servidor dá a impressão digital de cada pedaço de um ficheiro (SPEC § 22.1), o Pulka verifica cada pedaço antes de o instalar ou escrever, seja quem for que o enviou: o que não corresponde é pedido noutro lado, só esse. O menu do pacote, nas *Transferências*, diz quanto veio pelos espelhos. Enquanto o servidor faz a tua consola esperar pela vez, um ficheiro que os seus espelhos tenham chega deles entretanto, e o teu lugar fica guardado para os outros.

**Quando o servidor não responde** (desligado ou com a ligação cortada), o Pulka pode continuar com os seus espelhos se o servidor o permitir (SPEC § 27). Enquanto responde, dá a esta consola um passe, válido até uma data que ele escolhe e renovado com o tempo, que abre os ficheiros a que a sua conta tem direito. O Pulka guarda-o com o catálogo. Quando o servidor se cala, uma transferência em curso continua pelos espelhos no ponto onde estava, o *Catálogo* mostra os jogos do servidor tal como estavam e di-lo, e o Pulka volta ao servidor assim que este responde. O seu acesso nunca é enviado a um espelho e tudo o que chega é verificado. Um servidor em manutenção, ou que recusa esta consola, não é contornado. *Ligações › Quando um servidor não responde* desativa isto e diz, para cada servidor, até quando é possível. Um ficheiro com mais de 16 MB cujos pedaços o servidor não enumera espera pelo servidor.

**A partir de uma consola próxima.** Um servidor também pode deixar que as suas consolas deem umas às outras os jogos que instalaram (SPEC § 27.4). *Ligações › Quando um servidor não responde › Dar os meus jogos instalados* faz desta consola uma que dá: às consolas da sua conta, ou a todas as do servidor. O Pulka volta a ler o jogo instalado e entrega-o tal como o servidor o tinha, cada pedaço verificado antes de sair: só na sua rede local, só enquanto o Pulka estiver aberto, só a uma consola que mostre o passe do servidor, e não abaixo de 20% de bateria exceto a carregar. *Ir buscar às consolas próximas* faz com que esta consola lhes peça o que o servidor já não dá; só é consultada uma consola com um cartão assinado pelo servidor, e tudo o que chega é verificado. Ambas as opções estão desativadas até as ativar. Os jogos instalados antes desta versão, e os que a consola não consegue recompor de forma idêntica (pacotes comprimidos, a maioria das imagens de cartão de jogo), não são dados.

**Sem qualquer router.** *Ligação direta, sem router* (desativada até a ativar) acrescenta *Ligar duas consolas* no mesmo ecrã. Com as consolas lado a lado, carregue em *Dar jogos* numa e em *Receber jogos* na outra: ligam-se por rádio, mostram o mesmo código e a que recebe vai buscar à outra o que espera nas transferências. Ponha primeiro os jogos nas transferências: o catálogo continua visível sem o servidor. Aplicam-se os mesmos direitos que numa consola próxima e cada parte é verificada. Ambas saem do Wi-Fi e voltam depois. Nunca abre se o controlo parental restringir a comunicação. Ainda não testada em consolas.

| Dois servidores ao mesmo tempo | Servidor desligado, a partir dos espelhos |
|---|---|
| ![Dois servidores ao mesmo tempo](../../images/screenshots/together.png) | ![Servidor desligado, a partir dos espelhos](../../images/screenshots/away.png) |

| Quando um servidor não responde | Ligar duas consolas |
|---|---|
| ![Quando um servidor não responde](../../images/screenshots/nearby.png) | ![Ligar duas consolas](../../images/screenshots/link.png) |

## Emparelhamento

Um servidor deixa entrar uma consola quando uma pessoa deu o seu acordo do lado do servidor:

1. O Pulka mostra um código QR, o endereço do servidor e um código, com a impressão digital da chave do servidor quando o certificado é próprio.
2. Leia o código QR com um telemóvel, ou abra o endereço e introduza aí o código. Inicie sessão, confirme que o código (e a chave) é o mesmo nos dois ecrãs e deixe entrar esta consola.
3. O Pulka é avisado e guarda o que o servidor lhe deu: um token, ligado a uma chave que esta consola criou só para este servidor. Cada pedido é assinado com essa chave, por isso uma cópia do token sozinha não abre nada.

**Nome desta consola**, no mesmo ecrã, é o nome com que o servidor a mostra na sua lista: altere-o aí antes de dar o seu acordo. Nunca se escreve uma palavra-passe na consola.

**Tenho um código de convite** dispensa o telemóvel: introduza o código que lhe deu a pessoa que gere o servidor. Quando o servidor tem um certificado próprio, compare primeiro a chave mostrada com a dele: o convite só é enviado ao servidor que tem essa chave.

O token e a chave ficam guardados em `sd:/config/boreale/lantern.json`, selados para esta consola (cifrados e autenticados com chaves derivadas das da própria consola): uma cópia do cartão SD não abre nada noutro lado. *Terminar sessão*, em *A minha conta*, pede ao servidor que retire o acesso desta consola e depois apaga-os, seja qual for a resposta; eliminar o servidor ou mudar o seu endereço faz o mesmo. Quando não é possível contactar o servidor, o Pulka di-lo: esta consola fica na lista de dispositivos dele até a retirar de lá.

**Sessão fechada.** Quando o servidor deixa de aceitar esta consola (por ter sido retirada da sua lista de dispositivos, por exemplo), o Pulka diz que a sua sessão foi fechada e propõe iniciá-la de novo. O nome, os endereços e as definições do servidor mantêm-se.

## A sua conta no servidor

**A minha conta**, no botão **Servidor** do *Catálogo* quando o servidor tem contas, ou na página do servidor, mostra o que o servidor diz de si: o seu nome lá e o que pode fazer, os seus dispositivos e a sua atividade recente, que pode apagar. A página de conta do servidor abre-se no seu telemóvel com um código QR, e **Terminar sessão** também está lá. **Acerca deste servidor**, na página do servidor, mostra o endereço do servidor, o seu software, a sua chave e o que ele diz de si próprio. **Sincronizar**, no mesmo sítio, volta a ler o catálogo e as mensagens deste servidor e envia-lhe o que estiver em falta: o que aceitou partilhar e a cópia do dia.

**Mensagens**, no mesmo botão quando o servidor as aceita, serve para escrever a quem o gere e ler as suas respostas e anúncios. O sino avisa quando há alguma por ler. Uma mensagem pode trazer uma imagem e até três botões: um jogo ou um homebrew do servidor, um ecrã do Pulka, uma resposta a enviar, uma ligação mostrada como código QR. Nada se abre até premir um deles, nenhum botão instala algo por si só, e aquele para o qual o Pulka não tem nada não é mostrado. O Pulka procura novas mensagens ao iniciar, depois a cada cinco minutos, e a cada 45 segundos enquanto o ecrã delas está aberto. Uma mensagem também pode surgir como aviso breve ou como faixa no topo de *Início*, ou em ecrã inteiro ao iniciar o Pulka se o permitir para esse servidor; nunca sobre outro ecrã ou um jogo, nem durante uma instalação. *Definições das mensagens*, no ecrã delas, decide tudo isto servidor a servidor, para todas as apps Boréale, e o servidor só fica a saber quais viu se concordar. Uma mensagem que não pôde ser enviada fica no ecrã com o motivo, para enviar de novo ou alterar; remover uma retira-a só da sua vista. Se esta consola ainda não as pode ler, o sino e o ecrã propõem **Iniciar sessão de novo**. *A minha conta* também está nas *Ligações*, depois de iniciar sessão.

**Sessão iniciada antes.** Ao iniciar sessão, o Pulka pede ao servidor o catálogo, os cheats, os dados guardados, os pedidos, a conta e as mensagens; o servidor concede o que tem e o que aceitar. O Pulka pede também para lá guardar as suas próprias cópias encriptadas (abaixo). Um acesso não ganha direitos depois. Uma consola que iniciou sessão antes de o Pulka pedir a conta continua a funcionar como antes, e o sino propõe **Iniciar sessão de novo** para a ver; se não o fizer, nada mais muda. Depois de iniciar sessão de novo, o acesso antigo é retirado do servidor. O mesmo vale para as cópias: uma consola que iniciou sessão antes de o Pulka as pedir volta a iniciá-la uma só vez.

## Um acesso suspenso

Quem gere um servidor pode suspender o acesso de uma consola. Os ecrãs do Pulka desse servidor dizem-no então, com o que fica fechado entretanto e a quem perguntar, e não propõem um novo início de sessão, que nada mudaria. Desaparece sozinho quando a suspensão é levantada. O código de início de sessão no ecrã mantém-se enquanto for válido: se sair do ecrã e o voltar a abrir, mostra o mesmo.

Se indicou o motivo e a data de fim, os ecrãs também os dizem, e as suas mensagens continuam abertas, para ler e responder, se o servidor as mantiver abertas. A consola guarda a chave de dispositivo de um servidor depois de terminar a sessão e volta a enviá-la num novo emparelhamento, para que a suspensão não seja levantada dessa forma.

## Serviços

A página de um servidor enumera o que ele pode fazer com esta consola; cada linha diz **Ativado**, **Desativado**, **Proposto pelo servidor** ou **Obrigatório**:

- **Cópias de segurança encriptadas**: as do Pulka. Só um servidor de cada vez as guarda: ativá-las noutro muda-as para lá.
- **Dados de jogo guardados**: os dados gravados que envia a esse servidor. O Pulka pergunta uma vez, indicando o servidor, antes de o primeiro sair. Com o serviço ativado, **Gerir** envia as cópias sozinho e abre os dados que o servidor guarda; **Desativar** deixa de enviar. Um servidor pode não aceitar novos dados: os que tem continuam disponíveis.
- **Partilha com o servidor**: o que aceitou comunicar-lhe.
- **Mensagens**: o que o servidor pode saber das mensagens que viu. As mensagens leem-se em **A minha conta**.

Um servidor pode exigir as cópias ou os dados de jogo: diz isso antes de pedir um código de início de sessão, e uma consola já ligada nunca é bloqueada. Desativar um serviço aceite como obrigatório avisa primeiro: o Pulka deixa então de usar esse servidor até voltar a estar ativado.

Na mesma página há um interruptor para cada família que o servidor oferece: **Jogos**, **Fichas e imagens dos jogos**, **Homebrew**, **Batotas**, **Pedidos de jogos**, **Jogos deixados para esta consola**, **Desejos e jogos seguidos**, **Classificações**, **Espelhos e consolas próximas**, **Continuar sem o servidor** e **Servidores associados**. No início estão todos ligados. Se desligar um, o Pulka deixa de o pedir ao servidor e de o mostrar, sem apagar nada do cartão. Desligar **Jogos deixados para esta consola** também pede ao servidor que não envie nenhum. Com um servidor sem biblioteca de jogos, o *Catálogo* diz isso em vez de mostrar uma lista vazia.

## Cópias encriptadas do Pulka

Quando o servidor o oferece e quem o gere o ativou, **Cópias encriptadas** (*Ligações*, ou a página do servidor) guarda lá uma cópia do Pulka: as suas definições, a sua lista de desejos e os jogos que não quer ver sugeridos. É encriptada na consola antes de sair: o servidor não a consegue ler. Nunca inclui os seus servidores nem os respetivos acessos, nenhuma chave, nem os endereços que escreveu (bases de títulos, servidores de hora).

Da primeira vez, o Pulka pede o seu acordo e mostra uma **frase de recuperação** para anotar em papel; três dos seus grupos são pedidos de novo. Sem ela, e sem uma consola que ainda a tenha, ninguém consegue abrir estas cópias. É a mesma para todos os homebrews Boréale da consola: se o PlayGuard já tiver uma, não há nada de novo para anotar. Depois sai no máximo uma por dia, ao iniciar o Pulka quando algo mudou, ou de imediato com *Fazer uma cópia agora*. O sino avisa se o servidor recusar uma. Com o agente instalado (Switch 1), o agente termina uma cópia que ainda está a sair quando o Pulka é fechado, e o ecrã diz quando o pode fechar. A que não pôde sair espera em *As minhas cópias*, com *Enviar agora*; no arranque seguinte, o Pulka diz se o agente a enviou, e este desiste ao fim de três dias. É preciso um servidor cujo certificado seja garantido por uma autoridade pública, não um cuja chave tenha sido fixada.

O ecrã indica a maior cópia que o servidor aceita e quantas guarda por consola. Enquanto uma está a ser enviada, mostra o passo, o que já saiu da consola e o que contém (as definições, a lista de desejos, os jogos a não sugerir, cada um com o seu tamanho). Pode sair do ecrã: o envio continua enquanto o Pulka estiver aberto, e não começa um segundo. Fechar o Pulka interrompe-o. *Ver o conteúdo*, numa cópia já existente, mostra a mesma lista para essa.

*O que as minhas cópias contêm*, nesse ecrã, escolhe o que entra: as definições, a lista de desejos, os jogos a não sugerir (os três no início, pelo menos um). Uma lista vazia fica de fora. Quando uma parte escolhida não se consegue ler, nenhuma cópia é enviada e o sino avisa, para que as incompletas nunca expulsem as completas. Restaurar muda apenas o que a cópia contém; o resto fica na consola como está. Um servidor pode pedir para saber que tipos de dados uma cópia contém, com a versão do Pulka, nunca o conteúdo: só fica a saber se aceitar, e um servidor que o exige não recebe cópias novas sem isso.

Restaurar uma substitui as definições do Pulka, a lista de desejos e os jogos a não sugerir; os servidores ficam como estão. Uma cópia que não abre por inteiro, ou feita por um Pulka mais recente, não altera nada. Noutra consola, a frase de recuperação abre-as. *Parar as cópias* pergunta se quer manter ou apagar as do servidor. Se a cópia tiver dois tipos de dados ou mais, ao restaurá-la é primeiro perguntado quais repor, e só esses são transferidos.

## Partilha com o servidor

Quando quem gere o servidor pergunta o que há na sua consola, um único ecrã di-lo depois de iniciar sessão, ou ao abrir o Pulka: o que a consola enviaria, o que o servidor faz com isso e durante quanto tempo, e depois **Ativar tudo**, **Escolher** ou **Não, obrigado**. Nada sai antes do seu acordo, e com um servidor que não pergunta nada é proposto. O Pulka pode dizer o sistema (a versão, o modelo da consola, o Atmosphère e o agente Boréale), os jogos, atualizações e conteúdos adicionais instalados com as suas versões, os homebrews do cartão SD pelo nome e pela versão que dão a si próprios, e que mensagens viu. Quando o servidor o pede, o Pulka também pode dizer a que velocidade foram as suas transferências desse servidor em 4 semanas: quantas, a sua velocidade habitual, o que as abrandou, Wi-Fi e o seu sinal ou cabo, memória da consola ou cartão SD. Nunca o jogo nem o dia, e nenhum servidor recebe os números de outro. Só são guardados no cartão SD depois do seu acordo, e apagados se mudar de ideias; **Ver as velocidades enviadas**, no mesmo ecrã, mostra exatamente o que sai. Nunca o número de série, quem joga, quando nem durante quanto tempo, o nome de um ficheiro ou o espaço livre. O servidor conhece a consola pelo nome que lhe deu ao iniciar sessão e por um identificador tirado ao acaso só para esse servidor. Guardar um histórico da consola e contar os seus jogos nas classificações têm cada um a sua linha: *Escolher* deixa de fora o que não quer.

Depois, o Pulka envia-o uma vez por dia, no máximo, e após uma alteração; nunca por si só enquanto um jogo está aberto. **Partilha com o servidor** (*Ligações*, ou a página do servidor) mostra o que está ativo e para uma coisa ou tudo: o que desliga é apagado do servidor. Terminar sessão, eliminar o servidor ou mudar o endereço também apaga tudo lá, e mantém as suas cópias encriptadas. Se nessa altura não for possível contactar o servidor, o Pulka avisa: retire esta consola da sua conta lá, e o que ela partilhava vai com ela.

Um servidor pode **exigir** parte disto e **propor** outras linhas. Antes de dar um código de início de sessão, um ecrã mostra o que pede: as linhas exigidas estão bloqueadas, as propostas começam ativadas e nada é enviado até escolher. Se recusar, nada é enviado, nem sequer a recusa, e nenhum código é pedido. Um servidor em que já tinha sessão iniciada e que passa a exigir algo avisa, de imediato ou a partir da data que indicar. Até aceitar, o *Catálogo* diz *A aguardar o seu acordo*; após uma recusa, o Pulka deixa de o contactar e não conta isso como falha. **Ver o que ele pede**, no *Catálogo*, volta a mostrar a pergunta quando quiser. Desativar mais tarde uma linha exigida avisa primeiro. Uma versão anterior do Pulka não consegue iniciar sessão num servidor que exige algo. Uma transferência, cheats, gravações, um pedido ou um homebrew pedidos a um servidor assim dizem o mesmo e levam a esse ecrã: assim que aceitar, o que pediu continua. Entretanto, uma transferência fica na fila, ou vai buscar o ficheiro a outro dos seus servidores que o tenha, e nenhum ecrã se abre sozinho por causa dela.

## Jogos enviados para esta consola

A partir da sua conta no servidor, ou de outra aplicação com permissão para isso, pode enviar um jogo para esta consola em vez de o procurar aqui. **Jogos enviados para aqui**, que se abre a partir do sino, da primeira lista do *Início* ou das *Ligações*, mostra o que chegou: cada jogo com a sua capa, quem o enviou, o seu tamanho com atualizações e conteúdos adicionais, e o espaço que resta no cartão SD. Também pode começar no Atlas, na página de um jogo: [o guia do Bridge](https://bridge.lantern.boreale.dev/pt/send/?utm_source=github&utm_medium=docs) mostra os passos, do Atlas à consola.

- **Transferir** acrescenta-o às *Transferências*, como qualquer jogo do *Catálogo*.
- **Não, obrigado** recusa-o: sai da lista.
- Se não houver espaço suficiente, o jogo diz quanto falta: liberte espaço, ou recuse-o.

**Quando é enviado um jogo** (por baixo dos jogos, ou **Jogos enviados para aqui** na página do servidor) escolhe-se servidor a servidor, só para esta consola: **Perguntar-me primeiro**, como no início; **Transferi-lo logo**, exceto um jogo que precise da sua resposta, por exemplo por ser feito para um sistema mais recente; ou **Não aceitar nenhum**, que recusa também os que esperam. Com um limite de idade na conta, o Pulka pergunta sempre primeiro.

O Pulka verifica ao iniciar, e depois a cada minuto enquanto está aberto. O servidor fica a saber o que acontece a cada jogo enviado, e mais nada: visto, em transferência, instalado, recusado, ou falhado e porquê. Uma resposta dada quando o servidor está inacessível fica no cartão SD e é comunicada mais tarde; uma transferência interrompida continua onde parou. Uma consola que iniciou sessão antes de o Pulka poder receber jogos volta a iniciá-la uma única vez: o sino propõe-no.

## Uma só lista de desejos com a sua conta

Num servidor que o permita, a sua lista de desejos do Pulka e a da sua conta passam a ser uma só: um jogo desejado na página do servidor, no Atlas ou noutra consola aparece aqui, e vice-versa. O Pulka pergunta primeiro, para cada servidor, no sino e em *Ligações*:

- **Ter uma só lista**: as duas listas são reunidas e, depois, um jogo adicionado ou retirado de um lado também o é do outro.
- **Mantê-la nesta consola**: nada é enviado e nada é lido.

**A lista de desejos da sua conta**, que se abre a partir do último mosaico da lista de desejos do *Início* ou das *Ligações*, mostra-a por inteiro, primeiro os jogos que os seus servidores têm; Ⓐ abre um jogo, Ⓧ retira-o. Um jogo que nenhum servidor tem ainda fica nela, e o sino avisa quando um servidor o tiver.

Só são enviados os jogos que deseja, nunca o que está instalado. O que altera quando o servidor não está acessível fica no cartão SD e é comunicado mais tarde. **Deixar de a partilhar** deixa a cada lado os seus jogos; **Parar e apagá-la do servidor** termina-a também nos seus outros dispositivos. Se a lista tiver sido apagada no servidor, esta consola mantém a sua e pergunta antes de a enviar de novo. Uma consola que iniciou sessão antes de o Pulka saber fazê-lo volta a iniciá-la uma única vez: o sino propõe-no.

## O que um servidor oferece

O catálogo são as secções do servidor e os seus jogos, com os seus tamanhos e versões, e a sua mensagem do dia. Quando o servidor guarda fichas de títulos, o Pulka pede as dos primeiros 300 jogos: a sua editora, data, géneros e ícone preenchem o que a Nlib API não sabe (um jogo para o qual não tem página, ou sem rede), e o ícone aparece em *Transferências*. A página do jogo usa também a imagem larga da ficha como faixa, o seu texto curto como introdução (o da Nlib API substitui-o quando existe), as classificações etárias e, quando o servidor o indica, o nome da versão ao lado do número e o espaço que o jogo ocupa depois de instalado. Um servidor oferece mais ou menos do que isso, e o Pulka mostra o que ele oferece. Depois de lido o seu catálogo, o seu seletor **Servidor** no *Catálogo* tem até mais três linhas, e a ficha de um jogo até mais duas (no *Catálogo*, e na *Biblioteca* para um jogo desse servidor):

A página de um jogo mostra também o que a ficha do servidor diz a mais, quando o tem: as notas da crítica e dos jogadores, a popularidade (com a subida da semana), os jogos mais parecidos que o servidor lhe pode dar, outras lojas onde se vende, a descrição longa e as capturas quando a Nlib API não as tem, e de quem é cada texto e imagem. Um resumo da Wikipédia mostra sempre o seu crédito: a licença (CC BY-SA 4.0) e a página. Ⓐ sobre uma loja ou uma fonte mostra o endereço como código QR para um telemóvel; de resto, nada é aberto nem enviado. A ficha é lida de novo sempre que uma página é aberta.

- **Cheats**: os cheats do servidor, por jogo e build. **Instalar** escreve o ficheiro de uma build onde o Atmosphère o procura, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Instalar todas as builds** escreve-as todas, e o Atmosphère carrega a que corresponde à versão do jogo. Os códigos de uma build podem ser mostrados, e um ficheiro removido.
- **Cópias dos saves**: os saves de um utilizador (escolhido primeiro quando a consola tem vários) e as cópias deles no servidor. **Fazer agora uma cópia deste save** envia o save do jogo, com uma nota para o distinguir; **Repor nesta consola** substitui o save por uma cópia. O save que ele substitui é guardado primeiro no cartão SD, em `sd:/config/boreale/pulka/saves/<title id>/`, e reposto se algo correr mal. Um jogo tem de ter sido jogado uma vez na consola para haver um save onde repor uma cópia. Nada é escrito antes de essa cópia ser relida, e o que foi escrito também é relido. Não é possível repor um save numa Switch 2 (a escrita não está comprovada lá), nem com um jogo aberto.
- **Pedidos**: os jogos que pediu ao servidor e em que ponto está cada um: *Em espera*, *Agora no servidor* ou *Recusado*. Quando quem gere o servidor diz porque recusou um pedido, as suas palavras vêm a seguir; prima a linha para as ler por inteiro. **Pedir um jogo** encontra um pelo nome nas bases de dados de títulos, ou pelo seu title id.

O que uma pessoa pode fazer depende dos âmbitos que o servidor deu a esta consola ao emparelhar.

## Homebrew

Ao lado do homebrew dos servidores, o Catálogo lista o do Bivouac e o das fontes que adicionar: consulte [Fontes de homebrew](homebrew-sources.md).

O *Catálogo* lista o homebrew que um servidor oferece para a consola (SPEC § 8) quando o seu seletor *Mostrar* diz *Homebrew*: o seu nome, versão e autor, e se a consola o tem ou tem uma atualização. A *Biblioteca* mostra, com o mesmo seletor, o homebrew que a consola tem, e o *Início* ganha um mosaico com quantos têm uma atualização (também contados no distintivo do Início). **Instalar** obtém o pacote inteiro, verifica o seu tamanho e SHA-256 em função do que o servidor anunciou e depois escreve-o onde o perfil Switch indica: um único `.nro` em `sd:/switch/<id>/<id>.nro`, um overlay em `sd:/switch/.overlays/`, um arquivo descompactado na sua própria pasta. Cada ficheiro de um arquivo é verificado em função do manifesto do pacote antes de qualquer um ser colocado no sítio. Um pacote que escreve fora das suas próprias pastas (em `sd:/atmosphere/`, por exemplo) mostra primeiro cada caminho e só instala se concordar. Uma **atualização** de um único ficheiro reaproveita o que a cópia que já está no cartão SD contém: quando o pacote oferece um índice de blocos (SPEC § 22), só os blocos que diferem são descarregados, cada um verificado, e o ficheiro inteiro é verificado no fim (um servidor sem índice, ou um índice que não corresponde, dá o ficheiro inteiro como antes). Quando o servidor oferece pares (SPEC § 19), a consola pergunta primeiro, no máximo uma vez por minuto, às outras consolas emparelhadas da rede se alguma já tem o pacote: o que um par dá é verificado bloco a bloco e como um todo, como qualquer transferência, com uma autorização que nomeia este único ficheiro e nada das credenciais do servidor, e um par que não o tem ou falha é ignorado (veja abaixo o sentido inverso). Quando a instalação termina, a mensagem diz de onde veio o pacote: o par que o deu, ou quão pouco dele uma atualização teve de descarregar. Uma **atualização** remove também os ficheiros que a nova versão já não traz; **Remover** apaga o que o homebrew escreveu e as pastas que deixou vazias. Uma **porta** (um motor reconstruído para executar um jogo, SPEC § 8.6) precisa de ficheiros da sua própria cópia do jogo: o menu da porta tem **Verificar os dados do jogo**, que procura cada ficheiro necessário onde a entrada indica (em `sd:/switch/<port>/`, por exemplo), lê-o e diz quais faltam, cada um com o sítio onde o encontrar na sua cópia, ou se um ficheiro foi apenas encontrado e não verificado. Nada do jogo é alguma vez descarregado. Uma entrada cuja pasta de dados fica fora dos sítios que o perfil Switch permite para as portas não é listada. O que está instalado é guardado em `sd:/config/boreale/pulka/homebrew.json`. Com *Transferências › Partilhar homebrews com a rede* ativado (está desativado até o ativar), esta consola dá também os ficheiros de homebrew que instalou inteiros a partir de um servidor às outras consolas emparelhadas da mesma rede privada (SPEC § 19.4): responde às suas pesquisas de pares e só serve um ficheiro a um pedido que traga uma autorização de curta duração do servidor que nomeia, para esse único ficheiro, e só a endereços da sua própria rede, uma transferência de cada vez. Nunca serve um save, uma chave, um jogo ou uma definição. O que tem é listado em `sd:/config/boreale/pulka/peers.json`.

**Confiar noutra consola.** Quando outra consola da sua rede tem o ficheiro que instala, o Pulka pergunta antes de obter algo dela (SPEC § 19.6): **Recusar** (a opção predefinida, e o que B faz: o ficheiro vem do servidor), **Confiar uma vez** (apenas esta instalação) ou **Confiar sempre (fixar)** (a partir de agora, sem perguntar). Mostra a impressão digital do certificado com que a outra consola responde: compare-a com *Impressão digital desta consola*, em *Ligações › Troca com outras consolas* dessa consola. Se uma consola fixada mostrar outro certificado, ou deixar de cifrar a ligação, a pergunta volta, com o motivo. Uma que não diz quem é pode ser usada uma vez, nunca fixada. As consolas fixadas estão em *Ligações › Troca com outras consolas › Consolas de confiança*, onde pode esquecer uma. Uma consola que partilha os seus ficheiros fá-lo por HTTPS, com uma chave criada nela e guardada selada no seu cartão SD, pelo que a impressão digital se mantém.

**Controlo parental.** Quando o controlo parental da consola restringe a comunicação com outros, o Pulka recusa esta troca nos dois sentidos: não responde às procuras de outra consola, não lhe dá nada, não procura nenhuma e não obtém nada de nenhuma, nem de uma consola fixada. *Ligações › Troca com outras consolas* e o fim de uma instalação dizem-no. A troca recomeça sozinha enquanto as restrições estiverem levantadas com o PIN da consola, ou assim que esta for desativada. Se o controlo parental não puder ser lido, a troca também é recusada. O seu próprio servidor de biblioteca não é outra pessoa: as instalações a partir dele, os seus dados guardados e a sua procura na rede não mudam. O Pulka só lê esta definição: nunca a altera nem pede o PIN.

**Feito para a Switch 1 ou a Switch 2.** As duas consolas usam ficheiros `.nro`, e um feito para a outra consola pode não funcionar. Antes de transferir um homebrew, do servidor ou de outra consola, o Pulka lê o início do seu programa: as ferramentas da Switch 2 marcam aí o que geram. Numa Switch 1, um homebrew marcado para a Switch 2 é recusado. Numa Switch 2, o Pulka avisa se não estiver marcado para ela, e pode instalá-lo mesmo assim. Quando o servidor também tem o mesmo homebrew (mesmo nome, mesmo autor) para a sua consola, o Pulka propõe esse em vez dele. Os programas de um arquivo são verificados depois de transferido, antes de qualquer ficheiro ser colocado no lugar. Quando nada diz para que consola é, o Pulka di-lo e não adivinha. Numa Switch 2, o homebrew que um servidor disponibiliza só para a Switch 1 fica oculto: *Preferências › Mostrar homebrew da Switch 1* volta a mostrá-lo, no fim da lista e com o mesmo aviso. O que já está no cartão SD continua listado. Numa Switch 1, não se mostra o que é disponibilizado só para a Switch 2.

**Um pacote para um sistema mais recente.** Quando o servidor diz que um pacote precisa de um sistema mais recente do que o da consola, o Pulka avisa antes da transferência, com ambas as versões, e pode transferi-lo mesmo assim. Só recusa quando o próprio pacote declara essa versão. Uma versão ilegível é ignorada.

## Transferências

Um pacote é instalado à medida que chega: o instalador pede ao servidor os intervalos de que precisa, cada um um pedido assinado do cliente do SDK, por isso a instalação continua enquanto o pacote é descarregado e não ocupa espaço além do seu. Os conteúdos são verificados pelo instalador à medida que os lê; o SHA-256 do ficheiro inteiro só é verificado para um pacote obtido antecipadamente, que o cliente escreve no cartão SD (uma transferência interrompida retoma onde parou, com o ficheiro calculado de novo primeiro) e que é instalado a partir desse ficheiro quando está completo.

## Um servidor em manutenção

Quem gere um servidor pode pô-lo em manutenção durante algum tempo (SPEC § 4.4). Nada está então avariado: o Pulka diz *Em manutenção*, até quando se o servidor der uma hora, e as palavras deixadas pelo operador. O *Catálogo* fica como foi lido da última vez. O que for pedido entretanto espera nas *Transferências* com as que estavam em curso, e tudo continua sozinho, de onde parou, quando o servidor volta. Se outro dos seus servidores tiver o mesmo ficheiro, o Pulka vai buscá-lo aí, e o que vem dos outros servidores não espera. Uma manutenção prevista é anunciada no menu do servidor e nas notificações, com um lembrete um quarto de hora antes. **Tentar novamente** pergunta logo ao servidor.

## Certificados

Cada ligação é HTTPS com o seu certificado verificado; nenhuma definição desativa a verificação.

- Um servidor com um certificado de uma autoridade conhecida (Let's Encrypt, por exemplo) é de confiança tal como está.
- Um servidor **na sua rede** com um certificado próprio: o emparelhamento mostra a impressão digital da sua chave, junto ao código. Compare-a com a que o servidor mostra; depois de emparelhado, o servidor é de confiança apenas com essa chave (fixada).
- Reinstalado, ou com um novo certificado, o servidor mostra outra chave: o Pulka recusa-a. Escolha **A minha conta** na página do servidor, depois **Terminar sessão**, e inicie sessão de novo, depois de comparar a nova chave.

## Onde ficam guardados os servidores

`sd:/config/boreale/servers.json`: o nome, os endereços e o `uid` de cada servidor. As suas credenciais estão em `lantern.json`, por esse `uid`.

Os servidores são de todas as aplicações Boréale da consola: o que se adiciona, liga, altera ou elimina no Pulka fica igual no PlayGuard, e vice-versa, com um único acesso por servidor que tem os direitos das duas. O servidor lista assim a consola uma só vez, como *Boréale* e quatro caracteres se não lhe der um nome. O que aceita enviar continua próprio de cada aplicação. Terminar sessão numa termina nas duas. Uma aplicação ainda não atualizada mantém a sua lista até ser atualizada.

Voltar ao [README](../../README.md).
