# Onda do totem

Filtro do OBS que vê, pela imagem do Tibia, quem da pt vai tomar o dano da próxima onda do totem. O resultado aparece em
<https://totem.marcelod.com.br/>, com o mapa, a contagem e um apito para quem quiser.

Ele só usa a imagem que o OBS já está capturando. Não mexe no jogo e não lê a memória dele.

## Instalar

Precisa de Windows 64 bits e OBS 28 ou mais novo.

1. Baixe o `onda-totem-instalar.exe` na [última versão](../../releases/latest) e abra. O programa não é assinado, então o Windows pode
   mostrar um aviso. Clique em Mais informações e depois em Executar assim mesmo.
2. Abra o OBS. Se já estava aberto, feche e abra de novo.
3. Na captura do jogo, clique com o botão direito, Filtros, + e Onda do totem.
4. Escreva o nome da sala.

Se não quiser rodar o exe, baixe o `onda-totem-obs.zip`, feche o OBS e copie a pasta `onda-totem` para
`C:\ProgramData\obs-studio\plugins`. Se a pasta `plugins` não existir, crie. É o mesmo arquivo.

Isso só precisa ser feito uma vez. O filtro procura versão nova quando o OBS abre e a cada 30 minutos, e troca sozinho quando não tem totem
por perto, sem fechar o OBS. Dá para desligar em Atualizar sozinho.

Para desinstalar, feche o OBS e apague as pastas `onda-totem` de `C:\ProgramData\obs-studio\plugins` e de `%LOCALAPPDATA%`.

## Salas

Cada pt combina um nome e abre `totem.marcelod.com.br/nome`. Quem transmite escreve o mesmo nome no filtro. O nome tem de 3 a 24
letras sem acento, números ou hífen, e não precisa criar nada antes.

Não tem senha. Quem souber o nome consegue ver e transmitir na sala, então não use um nome fácil de adivinhar. A página inicial, sem nome,
só aceita quem tem código.

## O que precisa aparecer na imagem

O jogo inteiro, sem outra janela na frente, com os nomes e as barras de vida ligados. Coloque o filtro na fonte do jogo e não na cena.

O minimapa pode ficar em qualquer zoom ou até coberto. Só no andar 15 ele precisa aparecer, sem afastar o zoom.

Com o Party List aberto, a página mostra também a vida e a mana de cada um. O nível e a vocação o site procura na lista de quem está
online.

## Não está funcionando

Nas opções do filtro, clique em Atualizar o estado. Ele mostra o que está lendo.

| Mensagem | O que é |
|---|---|
| procurando a janela do jogo | ainda não achou o jogo na imagem |
| lendo, esperando duas ondas aparecerem na tela | já achou o lugar, falta acertar a hora da onda |
| sem totem por perto | longe do totem ele não envia nada |
| lendo a onda / enviando | está funcionando |
| falta o nome da sala ou o código | os dois campos estão vazios |
| o site recusou o código | código errado |
| sala cheia, já tem 12 transmitindo | espere alguém sair |
| código já em uso em outro lugar | tem outro OBS com o mesmo código |

Se o aviso estiver errando, abra uma [issue](../../issues) com o horário e o nome da sala.

## O que é enviado

Perto de um totem, o filtro manda a hora e o lado da próxima onda, os nomes da pt que aparecem na tela, a vida e a mana de cada um, quem vai
tomar o dano e um desenho de 17 x 13 casas em volta de você, com as paredes e as magic walls. Manda também quando acaba o seu amuleto,
o anel ou o boost de XP, e isso dá para desligar.

A página é pública, então quem abrir a sala vê esses nomes. Longe do totem ele não envia nada para a página.

### Registro

Algumas salas guardam um registro, para descobrir depois por que um aviso errou ou não saiu. Quem liga sou eu, sala por sala. Nas outras,
nada disto é enviado.

Na sala com registro vai tudo o que o filtro leu: por onde cada um da pt andou no mapa, a vida, as magic walls, quais ondas viu, o que disse de
cada pessoa e quem tomou. Vão também os tempos de cada parte, o uso do processador e da memória, a versão do OBS e as mensagens do filtro.
A página manda quem você escolheu para apitar, se o apito tocou e qual é o seu navegador.

As imagens são estas:

- cinco da janela do jogo quando o aviso erra, e de vez em quando nas ondas que deram certo ou que ele não viu, para conferir;
- uma da captura inteira, reduzida, quando ele se perde perto do totem. Só se a fonte for o jogo, uma janela ou um vídeo, nunca a tela toda
  do computador.

Nessas imagens aparece o que estiver no jogo na hora, inclusive o chat. O registro não fica na página, só eu vejo, e é apagado depois
de 60 dias. Ele sai devagar e nas horas calmas, para não atrasar o aviso.

Para não mandar, desmarque a opção do registro, ou só a das imagens. Vale na hora.

## Ele erra

Medi na hunt de 26/12, com a 1.5.0, duas horas e três pessoas transmitindo. De uns 720 danos que deu para conferir, 85% tiveram aviso antes.
Dos que não tiveram, a maioria entrou na área a menos de meio segundo da onda, e aí não dá tempo.

Outras 200 vezes ele avisou e a pessoa não tomou, quase sempre porque saiu da área. Na dúvida ele avisa.

## Compilar

Com o Visual Studio 2022 ou o Build Tools, com C++ e o SDK do Windows. Não precisa do código do OBS.

```powershell
powershell -ExecutionPolicy Bypass -File src\compilar.ps1 -Saida build
```

A DLL e o instalador saem em `build\obj`. O caminho da imagem até o apito está em [ARQUITETURA.md](ARQUITETURA.md), com o que cada
arquivo faz. Sobre segurança, veja [SECURITY.md](SECURITY.md).

## Licença

GPL 2.0 ou mais nova, igual ao OBS. É um projeto de fã, sem ligação com a CipSoft nem com o OBS.
