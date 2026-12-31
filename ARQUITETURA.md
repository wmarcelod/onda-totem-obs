# Arquitetura

O totem solta uma onda a cada 6 segundos, na ordem norte, leste, sul, oeste. O alcance é de 16 casas, em cone. Parede e magic wall seguram.

Fluxo: OBS, filtro, `POST /publish`, servidor, WebSocket, página.

## Filtro

A DLL tem duas partes. `casca.cpp` registra o filtro no OBS e cuida da atualização. O resto é o miolo, que pode ser trocado sem fechar o OBS. A
interface entre os dois está em `nucleo.h`.

São três threads além da de vídeo: leitura, envio e registro. Um quadro é copiado a cada 50 ms, só com os pedaços usados (`recorte.h`).

A leitura (`visao.cpp`) tira de cada quadro:

- a janela do jogo, pela área que se mexe;
- a posição no mapa;
- a pt, pelo escudo e pelo nome;
- as magic walls, por modelo (`muro.h`), a cada 0,1 s. Entram com duas leituras de nota acima de 0,74, ou uma acima de 0,85. Saem com três seguidas
  da casa vazia (nota menor que 0,35);
- a onda, comparando o rosa de cada casa com o de cerca de 0,1 s antes. Vale com 5 casas ou mais acesas no cone de um lado. A nota é a parte do cone
  que acendeu menos 1,5 vez a parte de fora;
- vida e mana (`lista.cpp`), amuleto, anel e boost (`avisos.cpp`);
- a recarga do Gran Sio (`recarga.cpp`), na barra embaixo da janela do jogo;
- a marca do swap (`troca.cpp`), na casa de cada um da pt.

## Gran Sio

A barra de recarga tem 10 ícones fixos, um por grupo de magias, de 25 em 25 px. A 255 px do primeiro começam as magias em recarga, em qualquer
ordem. O filtro acha a barra pelos ícones fixos (média das 10 correlações de 0,8 ou mais) e olha 16 posições a cada 0,1 s.

O ícone do Sio (`exura sio`) tem 0,84 de correlação com o do Gran Sio. Por isso cada posição é comparada com os dois: vale com nota de 0,8 ou mais no
Gran Sio, 0,08 acima da nota do Sio, em duas leituras seguidas.

A volta é 60 s depois da primeira leitura, ou quando o ícone some por 0,4 s com a barra na tela. A linha branca embaixo do ícone (14 px no uso, 0 na
volta, 4,2 s por px) erra até 1 px, cerca de 4 s. Ela só define a volta em dois casos: o filtro não viu o uso (abriu no meio da recarga, ou a barra
estava tampada), ou discorda da contagem por mais de 3 px em três leituras seguidas. Se a hora passa e o ícone continua lá por mais de 1 s, a volta é
recalculada pela linha, de uma vez. Com 90 s sem ver a barra, o estado é descartado.

## Swap

Algumas criaturas trocam de lugar com alguém da pt. De 2,1 a 2,5 s antes, o jogo desenha um efeito na casa da pessoa: 10 quadros de 50 ms, linhas de 1
ponto de grossura. Cerca de metade das marcas não vira troca, porque a pessoa sai do alcance ou a criatura morre.

1. Grade. A janela achada pela leitura pode errar de 1 a 4 px, e isso borra linhas dessa grossura. Com 12 quadros, um a cada 0,4 s, o filtro mede onde a
   imagem começa a mudar (as bordas) e o deslocamento em que as viradas de um ponto do jogo para o outro caem nas colunas e linhas de maior diferença. A
   imagem é reduzida para 480 x 352, um ponto por ponto do jogo.
2. Fundo. Para cada casa, a mediana de cada ponto nos quadros de 0,3 s antes até 0,5 s depois, compensado o movimento da tela.
3. Nota. A opacidade do efeito nos pontos que cada quadro devia mostrar, menos a dos outros pontos do desenho. Vale acima de 0,24, com 7 quadros ou mais
   e caindo quando a hora é deslocada em um desenho (menos de 60% um antes, menos de 80% um depois).
4. Dono. Quem estava na casa ou ao lado. Se o nome estava coberto, quem sumiu da tela há menos de 8 s e podia ter chegado ali.

As casas da pt são conferidas em todo quadro. As vizinhas, e as que alguém fora da vista pode ter alcançado, passam antes por uma conta com três quadros do
efeito e 1/4 dos pontos. O resultado sai 0,4 s depois da marca, com 8 dos 10 quadros vistos.

## Posição

Três provas, tiradas de partes diferentes da tela:

1. Chão da janela do jogo, contra o desenho de `chao.h` (andares 14 e 15, 2 x 2 pontos por casa). Cada ponto é dividido pelo brilho médio em volta, para
   tirar a luz do personagem. A nota é a correlação, até 1.
2. Minimapa, contra `mapa.h` (andares 13, 14 e 15), nos zooms 1, 2 e 4. A diferença é 1 menos a correlação. Ponto preto é área não explorada e fica fora
   da conta.
3. Nome das criaturas, contra os 5 que só existem nesses andares.

| Limite | Valor |
|---|---|
| nota do chão para aceitar um lugar | 0,42, e 0,12 acima do segundo melhor, duas vezes no mesmo canto |
| nota do chão para continuar no lugar | 0,28; abaixo disso por 0,6 s, procura de novo |
| diferença do minimapa para aceitar um lugar | 0,40 |
| diferença do minimapa para continuar no lugar | 0,52; acima disso por 2 s, procura de novo |
| pontos explorados do minimapa onde o mapa é vazio | menos de 20%, ao aceitar e a cada 0,4 s |
| troca de andar pelo minimapa, conferida a cada 0,4 s | diferença abaixo de 0,50 e 0,10 menor que a do andar atual |
| nota do nome da criatura | acima de 0,6; vale por 3 s |

A busca do chão no mapa inteiro roda a cada 0,3 s sem lugar: nota em metade das casas com uma linha a cada quatro, e depois nas 40 melhores e nas quatro
vizinhas de cada uma.

O chão confirma o lugar sozinho. Fora da hunt, em 1.184 quadros de 6 vídeos, a nota mais alta foi 0,37. Ele também nega: o lugar que veio só do minimapa é
descartado depois de duas notas seguidas abaixo de 0,28 (cerca de 0,6 s), ou quatro abaixo de 0,42.

Ignorar o preto do minimapa tem um custo: sala pequena é comparada com poucos pontos e pode bater com um trecho do mapa. Aconteceu em sala de boss, com 15%
dos pontos e diferença de 0,24. Os pontos onde o mapa é vazio separam os dois casos: até 1,3% na hunt e de 28 a 62% na sala.

O lugar que veio só do minimapa não gera hora de onda até ser confirmado por um destes:

- o chão da janela;
- uma criatura da lista na tela;
- diferença do minimapa menor que 0,05;
- duas ondas vistas na hora já conhecida, com até 0,35 s de erro, ou três que concordem entre si, sem hora conhecida.

A confirmação vale por 10 s sem nova prova, e só no mesmo lugar: cada lugar novo achado pelo minimapa, inclusive em troca de andar, começa sem ela. Com
uma criatura da lista na tela, o chão coberto por efeito não derruba o lugar.

## Cálculo do dano

Em `onda.cpp`. Para cada pessoa e cada lado, testa se a casa está no cone e se há parede no caminho.

Uma magic wall só conta se foi vista nos últimos 3 s e tem menos de 14,8 s. Ela dura de 16 a 24 s, mas em Optional PvP cai quando alguém pisa.
Em caso de dúvida, avisa.

A hora da onda vem das últimas 7 vistas na tela. Precisa de duas que deem a mesma hora para o lado norte, com até 0,35 s de diferença, e usa a mediana
das que concordam. A margem de erro é metade da distância entre a mais adiantada e a mais atrasada, no mínimo 30 ms, mais 0,02 ms por segundo sem ver
onda. Sem isso, ou sem lugar confirmado, não envia nada.

## Mensagem

JSON de até 3 KB por HTTPS. Envia quando algo muda, com intervalo mínimo de 90 ms, e repete a cada 1 s sem mudança. Leitura com mais de 2 s não é
enviada.

São três conexões. Se a resposta não chega em duas vezes a menor ida e volta conhecida mais 100 ms, a leitura seguinte sai por outra. O prazo de cada
envio é 1,5 s. A leitura que chega depois de uma mais nova recebe 410 e é ignorada. A diferença entre os relógios sai das três respostas de menor erro
dos últimos 10 min; o erro é meia ida e volta mais 0,1 ms por segundo de idade.

| Campo | Conteúdo |
|---|---|
| `id` | número sorteado quando o filtro abre |
| `at`, `side` | hora da próxima onda no relógio do servidor; lado (0 norte, 1 leste, 2 sul, 3 oeste) |
| `seen`, `error` | hora da leitura; margem de erro em ms |
| `people` | até 12 pessoas: nome, lados que pegam, casa no desenho, vida, mana, hora da marca do swap e criaturas na tela |
| `map` | desenho de 17 x 13 casas |
| `lacks` | amuleto, anel e boost que acabaram |
| `embrace` | hora em que o Gran Sio volta, no relógio do servidor; vazio antes do primeiro uso |

O filtro mede a diferença entre o relógio local e o do servidor antes de enviar.

## Servidor e página

A sala é o nome no endereço. Limites por sala e por visitante: tamanho e quantidade de mensagens, 12 transmissões por sala.

Com mais de uma transmissão, o servidor alinha os desenhos pelos totens e paredes em comum e junta num mapa só. Leitura que não bate com as outras
fica de fora.

A página recebe por WebSocket. Apitos: subindo, na mira; reto, andando para a área; descendo, só a magic wall segura. As escolhas ficam no
navegador.

## Registro

O conteúdo está no [README](README.md#registro). `trilha.h` grava o que mudou entre quadros. `diario.cpp` grava o que foi avisado 3, 2, 1, 0,5 e
0,15 s antes de cada onda e confere quem tomou. `pacote.h` monta o envio, que sai longe do totem ou sem ninguém na mira, e `selo.h` criptografa.

`sequencia.h` guarda na memória 17 imagens da captura em volta de cada onda, reduzidas para até 1280 pontos de largura, a partir da cópia que a
leitura já usa. Só vira JPEG quando alguém toma. Se o OBS atrasar mais de 1% dos quadros num minuto, para por 15 minutos.

## Arquivos

| Arquivo | Função |
|---|---|
| `casca.cpp` | registro no OBS e atualização |
| `plugin.cpp` | opções, cópia do quadro, quando enviar |
| `correio.h` | conexões, prazo do envio, relógio |
| `visao.cpp` | leitura do quadro |
| `onda.cpp` | hora da onda e quem ela pega |
| `lista.cpp`, `avisos.cpp` | Party List, amuleto, anel e boost |
| `recarga.cpp` | recarga do Gran Sio |
| `troca.cpp` | marca do swap |
| `diario.cpp`, `trilha.h`, `pacote.h` | registro |
| `sequencia.h` | imagens em volta da onda |
| `maquina.cpp` | dados do computador para o registro |
| `selo.h`, `chave_registro.h` | criptografia do registro |
| `mapa.h`, `chao.h`, `muro.h`, `avisos_modelos.h`, `lista_modelo.h`, `recarga_modelos.h`, `troca_modelos.h` | tabelas geradas |
| `testar.cpp` | roda a leitura em um vídeo, sem o OBS |
| `testar_recorte.cpp`, `testar_pacote.cpp`, `testar_selo.cpp`, `testar_sequencia.cpp`, `testar_lugar.cpp`, `testar_provas.cpp`, `testar_correio.cpp`, `testar_recarga.cpp`, `testar_troca.cpp` | testes |
| `instalar/` | instalador |
