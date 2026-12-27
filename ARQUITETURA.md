# Arquitetura

O totem solta uma onda a cada 6 segundos, na ordem norte, leste, sul, oeste. O alcance é de 16 casas, em cone. Parede e magic wall seguram.

Fluxo: OBS, filtro, `POST /publish`, servidor, WebSocket, página.

## Filtro

A DLL tem duas partes. `casca.cpp` registra o filtro no OBS e cuida da atualização. O resto é o miolo, que pode ser trocado sem fechar o OBS. A
interface entre os dois está em `nucleo.h`.

São três threads além da de vídeo: leitura, envio e registro. Um quadro é copiado a cada 50 ms, só com os pedaços usados (`recorte.h`).

A leitura (`visao.cpp`) tira de cada quadro:

- a janela do jogo, pela área que se mexe;
- a posição no mapa, comparando a cor do chão com `chao.h`. O minimapa é a reserva;
- a pt, pelo escudo e pelo nome;
- as magic walls, por modelo (`muro.h`);
- a onda, quando as casas do cone ficam rosa no mesmo quadro;
- vida e mana (`lista.cpp`), amuleto, anel e boost (`avisos.cpp`).

## Cálculo do dano

Em `onda.cpp`. Para cada pessoa e cada lado, testa se a casa está no cone e se há parede no caminho.

Uma magic wall só conta se foi vista nos últimos 3 s e tem menos de 14,8 s. Ela dura de 16 a 24 s, mas em Optional PvP cai quando alguém pisa.
Em caso de dúvida, avisa.

A hora da onda vem de duas ondas vistas na tela. Antes disso não envia nada.

O minimapa de algumas salas de boss parece um pedaço do mapa do totem. Se o lugar veio só dele, o filtro espera o chão da janela confirmar, ou duas ondas na hora já conhecida (três, sem essa hora).

## Mensagem

JSON de até 3 KB por HTTPS. Envia quando algo muda, até 10 vezes por segundo, e no mínimo uma vez por segundo.

| Campo | Conteúdo |
|---|---|
| `id` | número sorteado quando o filtro abre |
| `at`, `side` | hora da próxima onda no relógio do servidor; lado (0 norte, 1 leste, 2 sul, 3 oeste) |
| `seen`, `error` | hora da leitura; margem de erro em ms |
| `people` | até 12 pessoas: nome, lados que pegam, casa no desenho, vida, mana |
| `map` | desenho de 17 x 13 casas |
| `lacks` | amuleto, anel e boost que acabaram |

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
| `plugin.cpp` | opções, cópia do quadro, envio |
| `visao.cpp` | leitura do quadro |
| `onda.cpp` | hora da onda e quem ela pega |
| `lista.cpp`, `avisos.cpp` | Party List, amuleto, anel e boost |
| `diario.cpp`, `trilha.h`, `pacote.h` | registro |
| `sequencia.h` | imagens em volta da onda |
| `maquina.cpp` | dados do computador para o registro |
| `selo.h`, `chave_registro.h` | criptografia do registro |
| `mapa.h`, `chao.h`, `muro.h`, `avisos_modelos.h`, `lista_modelo.h` | tabelas geradas |
| `testar.cpp` | roda a leitura em um vídeo, sem o OBS |
| `testar_recorte.cpp`, `testar_pacote.cpp`, `testar_selo.cpp`, `testar_sequencia.cpp`, `testar_lugar.cpp` | testes |
| `instalar/` | instalador |
