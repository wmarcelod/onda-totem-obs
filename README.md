# Onda do totem: filtro para o OBS

Filtro de vídeo para o OBS que olha a imagem do Tibia que você já captura e mostra em
<https://totem.marcelod.com.br/> quem da party vai tomar o dano da próxima onda do totem.

Só lê a imagem que o OBS recebe. Não abre o jogo, não mexe nele e não grava nem envia vídeo.

## Instalar

Windows, OBS 28 ou mais novo, 64 bits.

1. Baixe o `onda-totem-obs.zip` na [última versão](../../releases/latest).
2. Feche o OBS.
3. Copie a pasta `onda-totem` de dentro do zip para `C:\ProgramData\obs-studio\plugins\` (crie a pasta `plugins`
   se ela não existir). O arquivo fica em
   `C:\ProgramData\obs-studio\plugins\onda-totem\bin\64bit\onda-totem.dll`.
4. Abra o OBS. Na fonte que captura o jogo: botão direito, **Filtros**, **+**, **Onda do totem**.
5. Cole o seu código.

O site só aceita quem tem código, e quem dá o código é o dono do site. Cada pessoa usa o seu.

## O que ele precisa ver

- O jogo inteiro na fonte, sem outra janela na frente. O filtro vai na fonte do jogo, não na cena.
- O minimapa, no zoom normal (1 ponto por casa).
- Os nomes e as barras de vida das pessoas ligados no jogo.

Em **Atualizar o estado**, dentro do filtro, aparece o que ele está lendo:

| Estado | O que quer dizer |
|---|---|
| `falta ver duas ondas do totem na tela` | já sabe onde você está; espera duas ondas para acertar a hora |
| `lendo a onda` e `enviando` | funcionando |
| `sem totem por perto` | longe de totem ele não envia nada |
| `o site recusou o código` | código colado errado |
| `este código já está em uso em outro lugar` | outra pessoa, ou outro OBS seu, está com o mesmo código |

## Avisos por voz

No meio da luta, a voz do Windows avisa quando acaba o amuleto, quando acaba o anel e quando você está sem boost de XP. Cada aviso tem uma
opção no filtro, e o botão **Ouvir a voz dos avisos** toca um exemplo.

- Funcionam em qualquer hunt, com totem ou sem, e sem código. Nada disso sai do seu computador.
- Para o amuleto e o anel, o inventário precisa estar visível na imagem. Para o boost, o botão **XP Boost** (na janela Skills ou na barra de XP).
- O amuleto e o anel só contam se estavam no lugar antes: quem joga sem eles não ouve nada. O aviso sai 3 segundos depois de o espaço ficar vazio.
- O som sai na saída padrão do Windows. Se a sua transmissão captura o áudio do computador, quem assiste também ouve.

## O que é enviado

Com um totem por perto: a hora da próxima onda, os **nomes das pessoas da sua party** que aparecem na tela,
de que lados cada uma toma o dano e um desenho de 17 x 13 casas em volta de você, com paredes e magic walls.
**A página é pública**: quem abrir o site vê esses nomes enquanto você envia. Vídeo, imagem, conversa e
coordenadas do mapa não saem do seu computador. Para parar, desligue o filtro.

No andar de cima, que não tem totem, o filtro envia só que a pessoa está em outro andar: ela não toma o dano e o site não apita por ela.

## O quanto acerta

Medido com vídeos de uma hunt, com dois OBS lendo ao mesmo tempo telas de duas pessoas diferentes, 0,3 s antes do dano:

| | acertou quem toma | disse livre e tomou | avisou e não tomou | sem resposta |
|---|---|---|---|---|
| tela da pessoa 1 | 48 | 0 | 3 | 22 |
| tela da pessoa 2 | 41 | 1 | 5 | 26 |
| as duas juntas | 66 | 1 | 2 | 4 |

"Sem resposta" é, na maioria, quem não estava naquela tela: quanto mais gente da party usa, menos sobra. Parte dos vídeos também serviu para
ajustar a leitura, então espere um pouco menos que isso. A versão 1.0.0 já foi usada com o jogo aberto, por duas pessoas; a troca de
andar da 1.0.1 e as novidades da 1.1.0 foram testadas em vídeos gravados. Ainda falta testar em outras resoluções e com outro zoom do minimapa. Não confie só nele.

## Compilar

Com o Visual Studio 2022 ou o Build Tools (C++ e SDK do Windows). O código do OBS não é necessário.

```powershell
powershell -ExecutionPolicy Bypass -File src\compilar.ps1 -Saida build
```

A DLL sai em `build\obj\onda-totem.dll`.

| Arquivo | O que faz |
|---|---|
| `src/plugin.cpp` | o filtro do OBS e o envio para o site |
| `src/visao.cpp` | lê um quadro: minimapa, nomes, escudos da party, magic walls e a onda |
| `src/onda.cpp` | junta as leituras: hora da próxima onda e quem ela pega |
| `src/avisos.cpp` | os avisos de amuleto, anel e boost de XP |
| `src/mapa.h`, `src/muro.h`, `src/avisos_modelos.h` | o mapa em volta dos totens, as fases da magic wall e os pedaços da tela que os avisos procuram |
| `src/testar.cpp` | mede a leitura em um vídeo, sem o OBS |

## Licença

GPL 2.0 ou mais nova, como o OBS. Projeto de fã, sem ligação com a CipSoft nem com o OBS Project.
