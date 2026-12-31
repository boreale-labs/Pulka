<!-- translated from docs/home-assistant.md, sha256 c6782d365af5 -->
# Home Assistant e o agente Boréale

O Pulka pode dizer ao [Home Assistant](https://www.home-assistant.io/) o que está a fazer: as transferências que faltam, a que está em curso, o espaço livre do cartão SD. Fá-lo através do **agente Boréale**, um pequeno programa que corre em segundo plano na consola e mantém uma só ligação ao seu broker MQTT para todos os homebrews Boréale (PlayGuard e Pulka, por agora). Cada homebrew acrescenta-lhe as suas próprias informações e ordens; o agente publica por si só as da própria consola.

Precisa de um broker MQTT (a aplicação Mosquitto do Home Assistant serve), da [integração Boréale](https://github.com/boreale-labs/boreale-ha) no Home Assistant e do Atmosphère na consola (o agente é um sysmodule).

## O que aparece no Home Assistant

- **Só do agente**, sem nenhum homebrew aberto: o hardware, a energia, a rede e o armazenamento da consola, se está online e quando foi vista pela última vez, e as notificações dos homebrews Boréale.
- **Com o Pulka**: *Pulka downloads left*, *Pulka download progress*, *Pulka last installed*, *Pulka SD card free space*, *Pulka downloading* e *Pulka download problem*, e os botões *Pause Pulka downloads* e *Resume Pulka downloads*. Aparecem enquanto o Pulka está aberto e ficam indisponíveis quando ele fecha. Os botões pausam a fila e retomam-na. O jogo que está a ser transferido e o motivo da última falha seguem com eles, para a integração os mostrar. Uma transferência interrompida que o Pulka volta a tentar sozinho conta como restante, não como falhada, até desistir.
- **Com o PlayGuard**: o controlo parental, o tempo de jogo, os jogos e as ordens do Home Assistant, como diz a sua própria documentação.

## Configurar a partir do Pulka

1. **Ligações › Home Assistant › Ligação ao broker**: ative *Ligar ao broker* e indique o endereço e a porta do broker, *Ligação segura (TLS)* se ele a usar, e o utilizador e a palavra-passe que espera. Estas definições são partilhadas: o PlayGuard e o agente leem o mesmo ficheiro (`sd:/config/boreale/link.conf`), por isso define-as uma só vez.
2. **Ligações › Componentes** e de novo **Agente Boréale**: escolha **Instalar**. O Pulka traz uma cópia do agente, coloca-a no cartão SD, inicia-a e verifica se responde; se o novo não responder, o anterior é reposto. **Iniciar com a consola** mantém-no a funcionar depois de um reinício.
3. No Home Assistant, adicione a integração Boréale: ela encontra a consola no broker por si só.

A mesma página propõe mais tarde **Atualizar** quando saiu um agente mais recente, **Parar agora** ou **Iniciar agora**, **Voltar à versão anterior** e **Remover**. Parar ou atualizar faz o agente sair do broker de forma limpa, para que o Home Assistant veja a consola ficar offline em vez de esperar por um tempo limite.

## Que versão do agente

O agente tem os seus próprios números de versão, distintos dos do Pulka. **Verificar agora** e **Verificar todos os dias**, no ecrã anterior, consultam as versões publicadas no GitHub; nada é instalado sem si. O Pulka só propõe um agente com o qual consegue comunicar. **Versões e compatibilidade** mostra as últimas e diz quando é preciso atualizar primeiro o Pulka.

O agente que vem com uma compilação de desenvolvimento do Pulka pode ser feito a partir de um commit e não de uma versão publicada: aparece então como `main` e esse commit. Não se atualiza sozinho; quando sai uma versão mais recente, **Voltar às versões publicadas** instala-a.

## Publicar o estado do Pulka

*Ligações › Home Assistant › Publicar o estado do Pulka (agente Boréale)* decide se o Pulka fala sequer com o agente. Desativado, fica em silêncio: sem transferências, sem espaço livre, sem botão, e as suas entidades ficam indisponíveis. O agente e os outros homebrews não são afetados.

## Bom saber

- O que o agente e o Pulka publicam vai só para o *seu* broker.
- A palavra-passe do broker é guardada em `link.conf` no cartão SD. O Pulka cifra-a para esta consola assim que todos os homebrews registados no cartão e o agente a consigam abrir (por agora, nunca na Switch 2); até lá fica em texto simples. Um homebrew de outro autor que leia o ficheiro por si já não obtém uma palavra-passe cifrada. Use um utilizador que só chegue aos tópicos desta consola, e TLS quando o broker o permitir.
- Um broker MQTT sem TLS também precisa do seu acordo: a palavra-passe passa sem encriptação e quem a ler pode enviar ordens. Se o broker estiver na Internet, cada ordem é confirmada na consola. Para isso o agente tem de estar atualizado; o Pulka avisa quando é demasiado antigo.
- O agente é instalado pelo Pulka ou pelo PlayGuard, aquele que usar primeiro; ambos gerem o mesmo.
