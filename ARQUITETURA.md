# Como funciona

O totem solta uma onda a cada 6 segundos, cada vez para o lado seguinte: norte, leste, sul, oeste. O mesmo lado volta depois de 24 segundos.
A onda vai até 16 casas e abre como um cone. Parede segura, e magic wall também, enquanto estiver de pé.

O filtro lê a imagem, calcula quem está no caminho e manda para o site. O servidor junta as leituras de todos da sala, e a página
mostra o mapa e apita.

## O filtro

São duas partes na mesma DLL. A casca (`casca.cpp`) é o que o OBS carrega: registra o filtro e cuida da atualização. O miolo é o
resto, e pode ser trocado por uma versão nova sem fechar o OBS. O que uma parte espera da outra está em `nucleo.h`.

A cada 50 ms ele copia o quadro que o OBS já tem. Depois de achar a janela do jogo, copia só os pedaços que usa (`recorte.h`). A leitura e
o envio rodam em threads separadas do vídeo, para não travar o OBS.

De cada quadro (`visao.cpp`) ele tira:

- a janela do jogo, pela parte da imagem que se mexe;
- o lugar no mapa, comparando a cor do chão com o mapa do andar dos totens (`chao.h`). Se um efeito cobre a tela, usa o minimapa;
- quem é da pt, pelo escudo e pelo nome em cima da pessoa;
- as magic walls, pelo desenho delas (`muro.h`);
- a onda, quando as casas do cone ficam rosa todas juntas;
- a vida e a mana (`lista.cpp`), e se acabou amuleto, anel ou boost (`avisos.cpp`).

## Quem toma o dano

A conta está em `onda.cpp`. Para cada pessoa e cada um dos quatro lados, ele vê se a casa está no cone e se não tem parede no meio.

A magic wall é a parte difícil, porque dura de 16 a 24 segundos e em mundo Optional PvP cai quando alguém pisa nela. Então ela só conta se
foi vista nos últimos 3 segundos e, se o filtro viu quando ela subiu, até 14,8 segundos depois. Na dúvida ele avisa. É melhor avisar à toa do que não avisar.

A hora da onda só é conhecida depois que duas aparecem na tela. Antes disso ele não envia nada.

## A mensagem

É um JSON de até 3 KB por HTTPS. Sai quando algo muda, no máximo umas dez vezes por segundo, ou uma vez por segundo se nada mudou.

| Campo | O que tem |
|---|---|
| `id` | número sorteado quando o filtro abre |
| `at`, `side` | hora da próxima onda no relógio do site, e o lado (0 norte, 1 leste, 2 sul, 3 oeste) |
| `seen`, `error` | hora da leitura e quanto ela pode errar, em ms |
| `people` | até 12 pessoas, com nome, lados que pegam nela, casa no desenho, vida e mana |
| `map` | desenho de 17 x 13 casas em volta de quem envia |
| `lacks` | se acabou amuleto, anel ou boost |

Antes de começar, o filtro mede a diferença entre o relógio do computador e o do site.

## O site

A sala é só o nome no endereço. Como não tem senha, o servidor limita tudo: tamanho e quantidade de mensagens, e 12 pessoas transmitindo por
sala.

Quando mais de um transmite, ele encaixa os desenhos pelos totens e paredes que aparecem nos dois e faz um mapa só. Assim dá para saber de
quem está fora da tela de um e na tela de outro. Se as leituras não batem, a página avisa.

A página recebe tudo por WebSocket e acerta o relógio dela com o do servidor. São três apitos: subindo é quem está na mira, reto é quem está
andando para a área, descendo é quem só tem a magic wall segurando. O que cada um escolhe fica no próprio navegador.

## O registro

Só nas salas em que eu ligo. O [README](README.md#registro) diz o que vai nele.

`trilha.h` anota tudo o que mudou de um quadro para o outro: gente, magic walls, ondas, vida. `diario.cpp` cuida de cada onda: guarda o que o filtro
disse 3, 2, 1, 0,5 e 0,15 segundos antes, e depois confere no desenho da onda quem tomou. `pacote.h` monta o envio, que espera uma hora
calma, longe do totem ou com ninguém na mira.

## Arquivos

| Arquivo | O que faz |
|---|---|
| `casca.cpp` | registra o filtro no OBS e troca a versão |
| `plugin.cpp` | opções, cópia do quadro e envio |
| `visao.cpp` | lê um quadro |
| `onda.cpp` | hora da próxima onda e quem ela pega |
| `lista.cpp`, `avisos.cpp` | Party List, amuleto, anel e boost |
| `diario.cpp`, `trilha.h`, `pacote.h` | o registro |
| `mapa.h`, `chao.h`, `muro.h`, `avisos_modelos.h`, `lista_modelo.h` | tabelas geradas a partir das imagens do jogo |
| `testar.cpp` | roda a leitura em um vídeo, sem o OBS |
| `testar_recorte.cpp`, `testar_pacote.cpp` | testes |
| `instalar/` | o instalador |
