<!-- translated from docs/homebrew-sources.md, sha256 4d01820edb50 -->
# Fontes de homebrew

Uma fonte é uma lista de homebrew que alguém publica em um site. O Pulka lê o [Bivouac](https://bivouac.boreale.dev/) desde a primeira inicialização: o índice do projeto Boréale, que abre cada arquivo da lista e diz o que encontrou. Você pode adicionar outras fontes no mesmo formato. Elas não precisam de nenhum servidor de biblioteca.

## Onde aparecem

No **Catálogo** e na **Biblioteca**, escolha **Homebrew**. O dos seus servidores e o das suas fontes ficam lado a lado; o primeiro botão mantém só um deles, o seguinte uma categoria. O nome da fonte está escrito em cada homebrew que não vem do Bivouac. O mesmo homebrew em duas fontes tem duas linhas: são dois arquivos.

A ordem é a nota, a melhor primeiro. **Ordenar e filtrar** tem as outras.

## Antes de instalar

Um homebrew pode fazer qualquer coisa no console. A página dele dá uma **nota de um a cinco**, segundo fatos verificados pela fonte, e diz em uma linha o que saber antes de instalar: abra a linha para ver o resto.

| O que é dito | O que significa |
|---|---|
| Atua no sistema | Atua na inicialização do console, no software de sistema, no hardware ou nos arquivos de sistema. O sinal é igual para todos: vem do que o homebrew faz, nunca do que o autor admite. |
| O que o autor documenta | Uma informação, com a forma de se proteger. Não tira nada do homebrew: nem a nota nem o lugar. |
| Ainda sem nota | Falta uma resposta para dar uma nota. Não é nada contra o homebrew. |
| Riscos não verificados | Ninguém verificou. Não é mau sinal nem uma promessa. |
| Nenhum risco conhecido | Alguém procurou e não encontrou nenhum. Não é uma promessa. |

Quando um erro pode bloquear o console ou danificá-lo, o Pulka pergunta uma única vez, mantendo o botão pressionado.

## Instalar e atualizar

O arquivo vem da página do autor. O Pulka compara o tamanho e o SHA-256 com o que a fonte informa antes de gravar qualquer coisa, e não instala nada se forem diferentes. O que um homebrew precisa é oferecido junto. Um arquivo de configurações que já esteja em `sd:/config/` nunca é substituído. Um caminho fora de `sd:/switch/` e `sd:/config/` é mostrado primeiro. Um arquivo que o Pulka não sabe abrir (um `.7z`) fica com você: a página dele abre como código QR.

- **As atualizações** vêm da fonte de onde o homebrew foi instalado, nunca de outra. **Atualizar tudo** inclui as dos servidores e as das fontes.
- **Reinício**: um homebrew que inicia com o console funciona depois de reiniciar. O Pulka avisa.
- **Não está mais na fonte**: fica no cartão SD e continua funcionando, sem atualizações.
- **Instalado à mão**: o Pulka reconhece o arquivo exato de uma fonte e pode **acompanhar as atualizações**. Quando só o nome coincide, pergunta antes de substituir qualquer coisa.
- **Sem manutenção**: a página coloca os substitutos no topo, o mais bem avaliado primeiro.

## Seu acampamento, entre o celular e o console

"Meu acampamento" é a lista de homebrew que você guarda no site do Bivouac. No menu dos homebrew, **Meu acampamento Bivouac** o passa nos dois sentidos por código QR.

- **Enviar para o celular**: o código contém os homebrew instalados aqui que o Bivouac conhece. Leia-o e o Bivouac os abre no celular. A partir de cerca de noventa homebrew, o código contém os primeiros e a tela avisa.
- **Receber do celular**: leia o código e confirme no celular, que precisa estar na mesma rede local. O console mostra então o que chegou, com a nota de cada um. Nada vem marcado: você escolhe, e depois vêm as mesmas perguntas de qualquer instalação.

Para receber, o Pulka só escuta na rede local enquanto essa tela está aberta, cinco minutos no máximo, para um único acampamento e com um código aleatório a cada vez. Ele só tira daí uma lista de nomes. Essa conexão não é criptografada: alguém na mesma rede poderia ler esses nomes.

## Adicionar uma fonte

*Conexões › Fontes de homebrew › Adicionar uma fonte* aceita um endereço `https://`. O Pulka lê o endereço e mostra o nome e o site antes de você aceitar. O Bivouac não verifica nada das outras fontes: adicione só as de pessoas em quem você confia.

Cada fonte pode ser desativada, lida de novo ou removida; o Bivouac só pode ser desativado. O Pulka lê uma fonte no máximo uma vez por dia e guarda a última cópia para quando ela não responder. Quando uma fonte diz que mudou de endereço, o Pulka pergunta antes de segui-la. A lista está em `sd:/config/boreale/pulka/sources.json`.

## Publicar uma fonte

Uma fonte são alguns arquivos JSON em qualquer site: [o formato](https://github.com/boreale-labs/Bivouac/blob/main/docs/source.md) é aberto. O Pulka não lista nada que sirva à pirataria e nunca se instala a partir de uma fonte.
