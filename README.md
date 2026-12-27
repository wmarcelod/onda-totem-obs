# Onda do totem: filtro para o OBS

Filtro de vídeo para o OBS que olha a imagem do Tibia que você já captura e mostra em
<https://totem.marcelod.com.br/> quem da party vai tomar o dano da próxima onda do totem.

Só lê a imagem que o OBS recebe. Não abre o jogo, não mexe nele e não grava nem envia vídeo. Imagem só sai do computador no caso descrito em
[Registro](#registro), que é de salas que pedem.

## Instalar

Windows, OBS 28 ou mais novo, 64 bits.

1. Baixe o `onda-totem-instalar.exe` na [última versão](../../releases/latest) e abra. O programa não é assinado, então o Windows pode
   mostrar um aviso azul: **Mais informações**, **Executar assim mesmo**.
2. Abra o OBS (se já estava aberto, feche e abra de novo). Na fonte que captura o jogo: botão direito, **Filtros**, **+**, **Onda do totem**.
3. Em **Nome da sala**, escreva o nome que a sua party combinou. Quem recebeu um código deixa o nome vazio e escreve o código.

**Sem abrir o instalador:** baixe o `onda-totem-obs.zip` na mesma página, feche o OBS e copie a pasta `onda-totem` do ZIP para
`C:\ProgramData\obs-studio\plugins` (se `plugins` não existir, crie). É o mesmo arquivo que o instalador põe lá, e só precisa ser feito
uma vez: ele também se atualiza sozinho.

O instalador só copia um arquivo, `C:\ProgramData\obs-studio\plugins\onda-totem\bin\64bit\onda-totem.dll`. Para desinstalar, feche o OBS e
apague as pastas `onda-totem` de `C:\ProgramData\obs-studio\plugins\` e de `%LOCALAPPDATA%`.

### Salas

Cada party tem a sua página: combine um nome, com 3 a 24 letras sem acento, números ou hifens, e abra `totem.marcelod.com.br/nome`. Quem
transmite escreve o mesmo nome no filtro, em **Nome da sala**, e a linha **Página** mostra para onde a leitura vai. Não precisa criar nada antes. Quem souber o nome também pode ver e transmitir nela, então
escolha um que não seja óbvio. A página inicial, sem nome, só aceita quem tem código.

### Atualização

O filtro se atualiza sozinho. Quando o OBS abre e a cada 30 minutos, ele pergunta ao site se há versão nova, baixa, confere a assinatura
de quem fez o filtro e troca, sem fechar o OBS e só longe de totem. Se a versão nova derrubar o OBS duas vezes, ele volta para a anterior.
Para desligar, desmarque **Atualizar sozinho** no filtro.

Como tudo funciona, da imagem ao apito, está em [ARQUITETURA.md](ARQUITETURA.md). Como a atualização é conferida, o que sai do
computador e como relatar um problema de segurança, em [SECURITY.md](SECURITY.md).

## O que ele precisa ver

- O jogo inteiro na fonte, sem outra janela na frente. O filtro vai na fonte do jogo, não na cena.
- O minimapa pode estar em qualquer zoom, ou coberto. Só no andar 15 ele precisa aparecer, sem afastar o zoom.
- Os nomes e as barras de vida das pessoas ligados no jogo.

Em **Atualizar o estado**, dentro do filtro, aparece o que ele está lendo:

| Estado | O que quer dizer |
|---|---|
| `falta ver duas ondas do totem na tela` | já sabe onde você está; espera duas ondas para acertar a hora |
| `lendo a onda` e `enviando` | funcionando |
| `sem totem por perto` | longe de totem ele não envia nada |
| `falta o nome da sala ou o código` | os dois campos estão vazios |
| `o site recusou o código` | código errado |
| `a sala já tem 12 pessoas transmitindo` | espere alguém sair |
| `este código já está em uso em outro lugar` | outra pessoa, ou outro OBS seu, está com o mesmo código |

## Amuleto, anel e boost

O filtro percebe quando acaba o amuleto, quando acaba o anel e quando você está sem boost de XP. O aviso aparece **por escrito no site**,
embaixo do seu nome, só para quem liga **Avisar se acabar amuleto, anel ou boost** na página. Não há voz nem som.

- Para o amuleto e o anel, o inventário precisa estar visível na imagem. Para o boost, o botão **XP Boost** (na janela Skills ou na barra de XP).
- O amuleto e o anel só contam no meio da luta e se estavam no lugar antes: quem joga sem eles não é avisado.
- Vale enquanto o filtro está enviando, isto é, perto de um totem.
- Para não enviar isso, desmarque **Avisar no site se acabar amuleto, anel ou boost de XP** no filtro.

## Vida e mana da party

Com o painel **Party List** aberto no jogo, o filtro lê a vida e a mana de cada um e a página mostra as duas barras. As suas saem das
barras do próprio cliente. Sem o painel, a página mostra só a vida de quem está na tela. O nível e a vocação não vêm do vídeo: o site procura os nomes
na lista pública de quem está online no jogo e, se um nome foi lido com uma letra trocada, corrige.

## O que é enviado

Com um totem por perto: a hora da próxima onda, os **nomes das pessoas da sua party** que aparecem na tela,
de que lados cada uma toma o dano, a vida e a mana de cada uma, em porcentagem, um desenho de 17 x 13 casas em volta de você, com paredes e magic walls, e se
acabou o seu amuleto, o seu anel ou o seu boost de XP.
**A página é pública**: quem abrir o site vê esses nomes, a vida, a mana, o nível e a vocação enquanto você envia. Vídeo, conversa e
coordenadas do mapa não saem do seu computador. Para parar, desligue o filtro.

No andar de cima, que não tem totem, o filtro envia só que a pessoa está em outro andar: ela não toma o dano e o site não apita por ela.

### Registro

Para corrigir os avisos, uma sala pode pedir ao filtro um registro. Quem libera isso é quem cuida do site, sala por sala; nas outras, o filtro
não manda nada disto. Na sala que pede vão:

- de cada onda: o que o filtro disse de cada pessoa da party, por onde ela andou nos segundos em volta (em casas a partir de você, sem a
  posição no mapa), a vida dela, as magic walls e se a casa acendeu;
- de cada minuto: quanto levou cada etapa da leitura e do envio, a resolução, quantos núcleos o processador tem e os estados do filtro;
- quando o que o filtro disse de alguém não bate com o que a onda fez, ou quando ele não tinha dito nada de quem estava na tela: três imagens pequenas (480 x 352) da janela do jogo, só a parte do mapa. O que estiver escrito em cima dela, como nomes e falas, aparece.

Fica guardado na memória até uma hora calma (longe do totem, ou com ninguém na linha da próxima onda) e vai devagar, para não atrasar o aviso.
Não aparece na página: só quem cuida do site lê, e é apagado em 14 dias. Quando a sala pede, **Atualizar o estado** mostra a linha **Registro**.
Para não mandar, desmarque **Ajudar a corrigir** no filtro, ou só as imagens, na opção de baixo. Vale na hora, também para o que ainda
esperava para ser enviado; marcar de novo não libera as imagens tiradas antes.

## O quanto acerta

Medido no vídeo de uma hunt de 26/12/2026, pelo desenho da onda na tela. Só entram as ondas em que dá para ver com clareza quem ela pegou:

| | tomou e foi avisado | tomou sem aviso | avisado e não tomou | livre e não tomou |
|---|---|---|---|---|
| filtro 1.4.0 | 81 | 46 | 26 | 520 |
| filtro 1.4.1, na última meia hora | 42 | 17 | 31 | 218 |

Dos 17 sem aviso, 10 entraram na área logo antes da onda e 4 estavam atrás de uma magic wall que caiu. Contra isso a 1.5.0 avisa mais rápido e
confia menos nas paredes. Quem entra na área menos de 0,3 s antes não recebe aviso a tempo.
Testado em vídeos de 1080p. Não confie só nele.

## Compilar

Com o Visual Studio 2022 ou o Build Tools (C++ e SDK do Windows). O código do OBS não é necessário.

```powershell
powershell -ExecutionPolicy Bypass -File src\compilar.ps1 -Saida build
```

A DLL e o instalador saem em `build\obj`.

| Arquivo | O que faz |
|---|---|
| `src/casca.cpp` | o que o OBS carrega: registra o filtro e troca a versão |
| `src/plugin.cpp` | o filtro e o envio para o site |
| `src/instalar/` | o instalador |
| `src/visao.cpp` | lê um quadro: chão, minimapa, nomes, escudos da party, magic walls e a onda |
| `src/onda.cpp` | junta as leituras: hora da próxima onda e quem ela pega |
| `src/diario.cpp` | o registro de cada onda, para as salas que pedem |
| `src/avisos.cpp` | percebe quando acaba o amuleto, o anel ou o boost de XP |
| `src/mapa.h`, `src/chao.h`, `src/muro.h`, `src/avisos_modelos.h` | o mapa em volta dos totens, as fases da magic wall e os pedaços da tela que os avisos procuram |
| `src/recorte.h` | copia para a leitura só os pedaços do quadro que ela usa |
| `src/pacote.h` | monta cada envio do registro, e só põe as imagens se a opção ainda deixa |
| `src/nucleo.h` | o contrato entre a casca e o miolo |
| `src/testar.cpp` | mede a leitura em um vídeo, sem o OBS |
| `src/testar_recorte.cpp`, `src/testar_pacote.cpp` | testam `recorte.h` e `pacote.h`, também sem o OBS |

## Licença

GPL 2.0 ou mais nova, como o OBS. Projeto de fã, sem ligação com a CipSoft nem com o OBS Project.
