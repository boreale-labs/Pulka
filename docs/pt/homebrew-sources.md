<!-- translated from docs/homebrew-sources.md, sha256 4d01820edb50 -->
# Fontes de homebrew

Uma fonte é uma lista de homebrew que alguém publica num site. O Pulka lê o [Bivouac](https://bivouac.boreale.dev/) desde o primeiro arranque: o índice do projeto Boréale, que abre cada ficheiro da lista e diz o que encontrou. Pode adicionar outras fontes no mesmo formato. Não precisam de nenhum servidor de biblioteca.

## Onde aparecem

No **Catálogo** e na **Biblioteca**, escolha **Homebrew**. O dos seus servidores e o das suas fontes ficam lado a lado; o primeiro botão mantém só um deles, o seguinte uma categoria. O nome da fonte está escrito em cada homebrew que não vem do Bivouac. O mesmo homebrew em duas fontes tem duas linhas: são dois ficheiros.

A ordem é a nota, a melhor primeiro. **Ordenar e filtrar** tem as outras.

## Antes de instalar

Um homebrew pode fazer tudo na consola. A sua página dá-lhe uma **nota de um a cinco**, segundo factos verificados pela sua fonte, e diz numa linha o que saber antes de o instalar: abra a linha para ver o resto.

| O que é dito | O que significa |
|---|---|
| Atua no sistema | Atua no arranque da consola, no seu software de sistema, no seu hardware ou nos seus ficheiros de sistema. O sinal é igual para todos: vem do que o homebrew faz, nunca do que o seu autor admite. |
| O que o seu autor documenta | Uma informação, com a forma de se proteger. Não tira nada ao homebrew: nem a nota nem o lugar. |
| Ainda sem nota | Falta uma resposta para dar uma nota. Não é nada contra o homebrew. |
| Riscos não verificados | Ninguém verificou. Não é mau sinal nem uma promessa. |
| Nenhum risco conhecido | Alguém procurou e não encontrou nenhum. Não é uma promessa. |

Quando um erro pode bloquear a consola ou danificá-la, o Pulka pergunta uma só vez, mantendo o botão premido.

## Instalar e atualizar

O ficheiro vem da página do seu autor. O Pulka compara o tamanho e o SHA-256 com o que a fonte indica antes de escrever seja o que for, e não instala nada se forem diferentes. Aquilo de que um homebrew precisa é proposto com ele. Um ficheiro de definições já existente em `sd:/config/` nunca é substituído. Um caminho fora de `sd:/switch/` e `sd:/config/` é mostrado primeiro. Um ficheiro que o Pulka não sabe abrir (um `.7z`) fica consigo: a sua página abre como código QR.

- **As atualizações** vêm da fonte de onde o homebrew foi instalado, nunca de outra. **Atualizar tudo** inclui as dos servidores e as das fontes.
- **Reinício**: um homebrew que arranca com a consola funciona depois de a reiniciar. O Pulka avisa.
- **Já não está na sua fonte**: fica no cartão SD e continua a funcionar, sem atualizações.
- **Instalado à mão**: o Pulka reconhece o ficheiro exato de uma fonte e pode **seguir as atualizações**. Quando só o nome coincide, pergunta antes de substituir o que for.
- **Já sem manutenção**: a página põe os substitutos no topo, o mais bem avaliado primeiro.

## O seu acampamento, entre o telemóvel e a consola

«O meu acampamento» é a lista de homebrew que guarda no site do Bivouac. No menu dos homebrew, **O meu acampamento Bivouac** passa-o nos dois sentidos por código QR.

- **Enviar para o telemóvel**: o código contém os homebrew instalados aqui que o Bivouac conhece. Leia-o e o Bivouac abre-os no telemóvel. A partir de cerca de noventa homebrew, o código contém os primeiros e o ecrã di-lo.
- **Receber do telemóvel**: leia o código e confirme no telemóvel, que tem de estar na mesma rede local. A consola mostra então o que chegou, com a nota de cada um. Nada está assinalado: é você que escolhe, e depois vêm as mesmas perguntas de qualquer instalação.

Para receber, o Pulka só escuta na rede local enquanto esse ecrã está aberto, cinco minutos no máximo, para um único acampamento e com um código aleatório de cada vez. Só retira dele uma lista de nomes. Essa ligação não é cifrada: alguém na mesma rede poderia ler esses nomes.

## Adicionar uma fonte

*Ligações › Fontes de homebrew › Adicionar uma fonte* aceita um endereço `https://`. O Pulka lê-o e mostra o nome e o site antes de aceitar. O Bivouac não verifica nada das outras fontes: adicione só as de pessoas de confiança.

Cada fonte pode ser desativada, lida de novo ou removida; o Bivouac só pode ser desativado. O Pulka lê uma fonte uma vez por dia, no máximo, e guarda a última cópia para quando ela não responder. Quando uma fonte diz que mudou de sítio, o Pulka pergunta antes de a seguir. A lista está em `sd:/config/boreale/pulka/sources.json`.

## Publicar uma fonte

Uma fonte são alguns ficheiros JSON em qualquer site: [o formato](https://github.com/boreale-labs/Bivouac/blob/main/docs/source.md) é aberto. O Pulka não lista nada que sirva a pirataria e nunca se instala a si próprio a partir de uma fonte.
