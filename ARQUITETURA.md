# Como funciona

Este documento explica o caminho inteiro, da imagem do jogo até o apito na página, para quem nunca viu o projeto. O código do filtro
está em [`src/`](src/); o da página pode ser lido no próprio navegador, em <https://totem.marcelod.com.br/>.

## O problema, em uma frase

No jogo, um Radicular Totem solta uma onda a cada 6 segundos, cada vez para o lado seguinte, no sentido do relógio (norte, leste, sul,
oeste): o mesmo lado volta depois de 24 segundos. A onda alcança até 16 casas a partir do totem e se abre como um cone. Uma parede a
segura, e uma magic wall também, enquanto estiver de pé. Quem está no caminho toma o dano. O projeto mostra, antes de cada onda, para
que lado ela vai e quem da party está no caminho, e apita para quem quiser.

## O caminho

```mermaid
flowchart LR
  J[Jogo na tela] --> C[Captura do OBS]
  C --> F["Filtro<br/>lê 20 quadros por segundo"]
  F -- "mensagem JSON por HTTPS<br/>só perto de um totem" --> S["Servidor do site<br/>junta as leituras da sala"]
  S -- WebSocket --> P["Página da sala<br/>contagem, mapa e apito"]
```

1. **A imagem.** O filtro é posto na fonte do OBS que captura o jogo. A cada 50 ms ele copia o quadro que o OBS já tem. Não abre o jogo,
   não lê a memória dele e não mexe em nada: só olha a imagem.
2. **A leitura** ([`visao.cpp`](src/visao.cpp)). De cada quadro saem: onde fica a janela do jogo; em que lugar do mapa a pessoa está;
   quem da party aparece e em que casa; as magic walls; e o momento em que a onda passa.
3. **A conta** ([`onda.cpp`](src/onda.cpp)). Juntando as leituras, o filtro sabe a hora e o lado da próxima onda e, para cada pessoa,
   de que lados ela seria atingida.
4. **A mensagem** ([`plugin.cpp`](src/plugin.cpp)). Um JSON pequeno vai para o site por HTTPS, só perto de um totem e só quando algo
   mudou.
5. **O servidor.** Junta as mensagens de todos os que transmitem na mesma sala num desenho só e repassa à página por WebSocket.
6. **A página.** Mostra a contagem, o mapa e a lista de pessoas, e apita para as pessoas que o visitante escolheu.

## 1. Dentro do OBS

A DLL tem duas partes:

- a **casca** ([`casca.cpp`](src/casca.cpp)) é o que o OBS carrega. Ela registra o filtro, cuida da atualização e não muda mais em
  quem já instalou;
- o **miolo** (todo o resto) faz a leitura e o envio. A casca usa o miolo que veio com ela ou um mais novo, que ela mesma baixou e
  conferiu. O contrato entre as duas é a tabela de [`nucleo.h`](src/nucleo.h).

Cada filtro tem três threads próprias, para nunca segurar o vídeo do OBS:

| Thread | O que faz |
|---|---|
| leitor | lê o quadro, com prioridade abaixo da normal |
| carteiro | acerta o relógio com o site e manda a leitura |
| arquivista | manda o [registro](README.md#registro), devagar e só na hora calma |

A thread de vídeo do OBS só pede a cópia do quadro e a entrega ao leitor. Depois que a janela do jogo foi achada, só os pedaços da
imagem que a leitura usa são copiados ([`recorte.h`](src/recorte.h)).

## 2. A leitura de um quadro

| O que | Como |
|---|---|
| Janela do jogo | pela parte da imagem que se mexe: a área de 15 x 11 casas onde o jogo desenha |
| Lugar no mapa | pelo chão da janela, comparado com a cor média de cada casa do andar dos totens ([`chao.h`](src/chao.h)). Cada ponto é dividido pela claridade em volta, porque a luz muda de jogador para jogador |
| Lugar, na reserva | pelo minimapa (zoom 1, 2 ou 4), quando um efeito cobre a tela ou no andar que `chao.h` não tem |
| Andar | no andar de cima não há totem: lá ninguém toma o dano, e o filtro só diz que a pessoa está em outro andar |
| Pessoas da party | pelo escudo e pelo nome escrito em cima de cada um. No painel, um nome só vale depois de três leituras iguais |
| Vida e mana | do painel Party List e das barras do próprio cliente ([`lista.cpp`](src/lista.cpp)) |
| Magic wall | pela figura dela em cada casa ([`muro.h`](src/muro.h)): entra com duas leituras boas e sai com três leituras da casa vazia, cerca de 0,3 s |
| A onda | pela cor rosa que as casas do cone ganham, todas no mesmo quadro |
| Amuleto, anel, boost | pelos espaços do inventário e pelo botão do boost ([`avisos.cpp`](src/avisos.cpp)) |

## 3. Quem toma o dano

Para cada pessoa o filtro calcula, para cada um dos quatro lados, se a onda daquele lado a alcança: dentro do cone, a até 16 casas, sem
parede no caminho. A magic wall entra na conta com cuidado, porque ela acaba sozinha (dura de 16 a 24 segundos) e, em mundo Optional
PvP, cai quando alguém pisa nela:

- só conta a que foi vista nos últimos 3 segundos;
- a que o filtro viu nascer conta até 14,8 segundos depois (os 16, menos 1,2 de margem);
- na dúvida, a pessoa aparece como "toma dano". Um aviso a mais é melhor que um aviso a menos.

A hora da onda só é conhecida depois que duas ondas apareceram na tela. Até lá o filtro não envia nada.

## 4. A mensagem

Uma mensagem tem no máximo 3072 bytes. Os campos:

| Campo | O que é |
|---|---|
| `id` | um número sorteado a cada vez que o filtro abre, para o site separar quem transmite |
| `at`, `side` | a hora da próxima onda, no relógio do site, e o lado (0 norte, 1 leste, 2 sul, 3 oeste) |
| `seen`, `error` | a hora da leitura e a margem de erro, em ms |
| `people` | até 12 pessoas: nome, um bit para cada lado que a atinge (ou nada, se não está na tela), a casa no desenho, vida e mana em % |
| `map` | o desenho de 17 x 13 casas em volta de quem envia: livre, parede, totem, magic wall, e que lados alcançam cada casa |
| `lacks` | o que acabou para quem envia: amuleto, anel, boost |

As casas são contadas a partir do canto do desenho. Nenhuma coordenada do mapa do jogo é enviada, nem vídeo, nem conversa.

Antes da primeira leitura o filtro mede a diferença entre o relógio do computador e o do site, com algumas idas e voltas, e passa a
dizer a hora da onda no relógio do site. Ele envia quando algo muda, no máximo cerca de dez vezes por segundo (o site aceita 12 por
segundo de cada um), repete a cada segundo se nada mudou, e não envia uma leitura com mais de 2 segundos.

## 5. O servidor e as salas

Uma sala é só um nome no endereço (`totem.marcelod.com.br/nome`). Não há contas nem senha: quem transmite escreve o mesmo nome no
filtro. Por isso o servidor não acredita em uma mensagem só por causa de quem a mandou. Tudo tem limite (tamanho, frequência, até 12
transmitindo por sala) e, quando duas leituras discordam, a página avisa.

Com mais de uma pessoa transmitindo, o servidor encaixa os desenhos de todos pelos totens e paredes que eles têm em comum e monta um
mapa só. Assim a página sabe de quem está fora da tela de um e na tela de outro, e de magic walls que só um deles vê.

## 6. A página

- **O relógio.** O servidor diz a hora de cada mudança no relógio dele. A página mede a diferença entre esse relógio e o do navegador
  e desenha cada quadro a partir dela, sem somar atrasos.
- **O mapa.** Fica parado, e só as pessoas andam. Quem está no caminho da próxima onda aparece em vermelho; os outros, em verde.
- **O apito.** Só para as pessoas que o visitante escolheu, e só naquele navegador. São três, com o mesmo timbre:
  sobe = a pessoa está na mira; reto = ela está andando para a área; desce = só uma magic wall a protege.
- **O que fica guardado.** As escolhas (quem apita, som, zoom) ficam no navegador de cada um. A página não tem contas e não usa cookies.

## 7. A atualização

A casca pergunta ao site se há versão nova ao abrir o OBS e a cada 30 minutos, baixa, confere a assinatura e troca o miolo sem fechar o
OBS, só depois de 60 segundos sem totem por perto. Os detalhes, e o que essa conferência garante, estão em [SECURITY.md](SECURITY.md).

## Os números, e por que são esses

| Número | Onde | Por quê |
|---|---|---|
| 6 s e 24 s | regra do jogo | o intervalo entre duas ondas e a volta completa dos quatro lados |
| 16 casas | regra do jogo | até onde a onda vai |
| 50 ms | leitura | 20 quadros por segundo: um passo rápido no jogo leva cerca de 100 ms |
| 17 x 13 casas | desenho enviado | a janela do jogo mostra 15 x 11; vai uma casa a mais de cada lado |
| 3 s | magic wall | sem vê-la há mais tempo que isso, alguém pode ter pisado nela |
| 14,8 s | magic wall | ela dura pelo menos 16 s; a margem de 1,2 s cobre o atraso da onda e o de quem anda |
| 3 leituras | nomes do painel e fim da magic wall | uma leitura sozinha pode estar errada |
| 2 ondas | antes de enviar | com uma só não dá para saber a hora da seguinte com segurança |
| 12 por segundo | limite do site por pessoa | o filtro manda cerca de dez; acima disso o site recusa |
| 30 min e 60 s | atualização | de quanto em quanto pergunta, e quanto espera longe de um totem para trocar |
| 14 dias | registro | por quanto tempo o servidor guarda o que as salas que pedem mandam |

## Os arquivos

A tabela de arquivos está no [README](README.md#compilar). Os arquivos `chao.h`, `mapa.h`, `muro.h`, `avisos_modelos.h` e
`lista_modelo.h` são tabelas geradas a partir de imagens do jogo; não são escritos à mão.
