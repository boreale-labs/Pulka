<!-- translated from docs/home-assistant.md, sha256 c6782d365af5 -->
# Home Assistant e o agente Boréale

O Pulka pode dizer ao [Home Assistant](https://www.home-assistant.io/) o que está fazendo: os downloads restantes, o que está em andamento, o espaço livre do cartão SD. Ele faz isso pelo **agente Boréale**, um pequeno programa que roda em segundo plano no console e mantém uma única conexão com o seu broker MQTT para todos os homebrews Boréale (PlayGuard e Pulka hoje). Cada homebrew acrescenta a ele as próprias informações e ordens; o agente publica sozinho as do console.

Você precisa de um broker MQTT (o add-on Mosquitto do Home Assistant serve), da [integração Boréale](https://github.com/boreale-labs/boreale-ha) no Home Assistant e do Atmosphère no console (o agente é um sysmodule).

## O que aparece no Home Assistant

- **Só pelo agente**, sem nenhum homebrew aberto: o hardware, a energia, a rede e o armazenamento do console, se ele está online e quando foi visto pela última vez, e as notificações dos homebrews Boréale.
- **Com o Pulka**: *Pulka downloads left*, *Pulka download progress*, *Pulka last installed*, *Pulka SD card free space*, *Pulka downloading* e *Pulka download problem*, e os botões *Pause Pulka downloads* e *Resume Pulka downloads*. Eles aparecem enquanto o Pulka está aberto e ficam indisponíveis quando ele fecha. Os botões pausam e retomam a fila. O jogo que está sendo baixado e o motivo da última falha vão junto, para a integração mostrar. Um download interrompido que o Pulka tenta de novo sozinho conta como restante, não como falho, até ele desistir.
- **Com o PlayGuard**: o controle parental, o tempo de jogo, os jogos e as ordens vindas do Home Assistant, como a documentação dele diz.

## Configurar pelo Pulka

1. **Conexões › Home Assistant › Conexão com o broker**: ative *Conectar ao broker* e informe o endereço e a porta do broker, *Conexão segura (TLS)* se ele usar uma, e o usuário e a senha que ele espera. Essas configurações são compartilhadas: o PlayGuard e o agente leem o mesmo arquivo (`sd:/config/boreale/link.conf`), então você as define uma vez só.
2. **Conexões › Componentes** e de novo **Agente Boréale**: escolha **Instalar**. O Pulka traz uma cópia do agente, a coloca no cartão SD, a inicia e confere se ela responde; se a nova não responde, a anterior é recolocada. **Iniciar com o console** o mantém em execução depois de uma reinicialização.
3. No Home Assistant, adicione a integração Boréale: ela encontra o console no broker sozinha.

A mesma página depois oferece **Atualizar** quando saiu um agente mais novo, **Parar agora** ou **Iniciar agora**, **Voltar para a versão anterior** e **Remover**. Parar ou atualizar faz o agente sair do broker de forma limpa, então o Home Assistant vê o console ficar offline em vez de esperar um tempo limite.

## Qual versão do agente

O agente tem seus próprios números de versão, separados dos do Pulka. **Verificar agora** e **Verificar todos os dias**, na tela anterior, consultam as versões publicadas no GitHub; nada é instalado sem você. O Pulka só oferece um agente com o qual consegue se comunicar. **Versões e compatibilidade** mostra as últimas e diz quando é preciso atualizar o Pulka primeiro.

O agente que vem com uma compilação de desenvolvimento do Pulka pode ser feito de um commit e não de uma versão publicada: ele aparece então como `main` e esse commit. Ele não se atualiza sozinho; quando sai uma versão mais nova, **Voltar para as versões publicadas** a instala.

## Publicar o estado do Pulka

*Conexões › Home Assistant › Publicar o estado do Pulka (agente Boréale)* decide se o Pulka fala com o agente. Desativado, ele fica em silêncio: sem downloads, sem espaço livre, sem botão, e as entidades dele ficam indisponíveis. O agente e os outros homebrews não são afetados.

## Bom saber

- O que o agente e o Pulka publicam vai só para o *seu* broker.
- A senha do broker fica em `link.conf` no cartão SD. O Pulka a cifra para este console assim que todos os homebrews registrados no cartão e o agente conseguirem abri-la (por enquanto, nunca no Switch 2); até lá ela fica em texto puro. Um homebrew de outro autor que leia o arquivo por conta própria não obtém mais uma senha cifrada. Use um usuário que só alcance os tópicos deste console, e TLS quando o broker permitir.
- Um broker MQTT sem TLS também precisa do seu consentimento: a senha trafega sem criptografia e quem a ler pode enviar comandos. Se o broker estiver na internet, cada comando é confirmado no console. Para isso o agente precisa estar atualizado; o Pulka avisa quando ele é antigo demais.
- O agente é instalado pelo Pulka ou pelo PlayGuard, o que você usar primeiro; os dois gerenciam o mesmo.
