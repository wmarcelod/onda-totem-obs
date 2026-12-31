# Onda do totem

Filtro do OBS que lê a imagem do Tibia e mostra em <https://totem.marcelod.com.br/> quem da pt vai tomar o dano da onda do totem.
Não mexe no jogo nem lê a memória dele.

## Instalar

Windows 64 bits e OBS 28 ou mais novo.

1. Baixe e abra o `onda-totem-instalar.exe` da [última versão](../../releases/latest). Ele não é assinado: se o Windows avisar, clique em
   Mais informações e Executar assim mesmo.
2. Reinicie o OBS.
3. Na captura do jogo, botão direito, Filtros, +, Onda do totem.
4. Escreva o nome da sala.

Sem o exe: feche o OBS e extraia a pasta `onda-totem` do `onda-totem-obs.zip` em `C:\ProgramData\obs-studio\plugins`.

O filtro se atualiza sozinho. Para desligar, desmarque Atualizar sozinho.

Para desinstalar, feche o OBS e apague a pasta `onda-totem` de `C:\ProgramData\obs-studio\plugins` e de `%LOCALAPPDATA%`.

## Salas

Cada pt usa `totem.marcelod.com.br/nome` e escreve o mesmo nome no filtro. São de 3 a 24 letras sem acento, números ou hífen.

A sala não tem senha: quem souber o nome vê e transmite. A página sem nome só aceita transmissão com código.

## Captura

- O filtro vai na fonte do jogo, não na cena.
- O jogo precisa aparecer inteiro, sem janela na frente, com nomes e barras de vida ligados.
- O minimapa não é obrigatório. Ele ajuda quando um efeito cobre o chão, nos zooms 1, 2 e 4.
- O Party List aberto é opcional. Ele dá a vida e a mana da pt.

## Status

Em Atualizar o estado, nas opções do filtro:

| Mensagem | Significado |
|---|---|
| procurando a janela do jogo | não achou o jogo na imagem |
| lendo, esperando duas ondas aparecerem na tela | falta calibrar a hora da onda |
| lugar achado só pelo minimapa, esperando o chão, um bicho da hunt ou as ondas confirmarem | pode ser uma sala parecida; não envia nada |
| sem totem por perto | não envia nada |
| lendo a onda / enviando | funcionando |
| falta o nome da sala ou o código | os dois campos estão vazios |
| o site recusou o código | código errado |
| sala cheia, já tem 12 transmitindo | limite da sala |
| código já em uso em outro lugar | outro OBS com o mesmo código |

Para relatar um erro, abra uma [issue](../../issues) com o horário e o nome da sala.

## O que é enviado

Só perto de um totem:

- hora e lado da próxima onda;
- nome, vida, mana e posição de quem é da pt, e quem vai tomar o dano;
- desenho de 17 x 13 casas em volta, com paredes e magic walls;
- quem foi marcado para o swap e quantas criaturas havia na tela, quando o Gran Sio (`exura gran sio`) de quem está com o filtro volta da recarga, e se
  acabou o amuleto, o anel ou o boost de XP (dá para desmarcar).

A página é pública.

### Registro

Em algumas salas o servidor guarda um registro para depuração. Eu ligo por sala. Nas outras, nada disto é enviado.

- Tudo o que o filtro leu: posição da pt no mapa, vida, magic walls, ondas, o que avisou e quem tomou.
- No servidor, uma vez por segundo: vida, mana, nível e casa de cada um da pt. A cada onda, o mapa juntado de todas as transmissões. Cada uso do
  Gran Sio.
- Tempos de cada etapa: desenho, cópia, leitura, envio e resposta.
- Computador: Windows, processador, memória, placa de vídeo e driver, monitores, tipo de rede, versão e ajustes do OBS, e o uso de cada um por
  minuto. Diz se a janela da frente é o jogo, o OBS ou outra, sem o nome. Não vai nome do computador ou da conta, IP local, número de série nem
  lista de programas.
- Cinco imagens da janela do jogo quando o aviso erra, e uma amostra das outras ondas.
- Até 17 imagens reduzidas da captura inteira, de 2 s antes a 1 s depois da onda, quando quem está com o filtro toma o dano ou alguém toma sem
  aviso.
- Uma imagem reduzida da captura inteira quando ele perde a leitura perto do totem.
- Da página: quem foi escolhido para apitar, se o apito tocou e o navegador.

A captura inteira só vale para captura de jogo, de janela ou vídeo. Na de monitor, a sequência leva só a janela do jogo e a de leitura perdida não
é enviada.

As imagens mostram o que estiver no jogo, inclusive o chat. O registro do filtro sai do computador criptografado e só eu tenho a chave; o servidor
guarda sem conseguir abrir. A leitura ao vivo e o que vem da página não passam por essa criptografia, só pelo HTTPS. Nada é apagado por prazo. Para
não enviar, desmarque o registro ou só as imagens.

## Precisão

Hunt de 26/12, versão 1.5.0, duas horas, três transmitindo:

- cerca de 720 danos conferidos, 85% com aviso antes;
- dos sem aviso, a maioria entrou na área a menos de 0,5 s da onda;
- cerca de 200 avisos sem dano, quase todos de quem saiu da área depois do aviso.

## Compilar

Visual Studio 2022 ou Build Tools, com C++ e o SDK do Windows. Não precisa do código do OBS.

```powershell
powershell -ExecutionPolicy Bypass -File src\compilar.ps1 -Saida build
```

A DLL e o instalador saem em `build\obj`. Detalhes em [ARQUITETURA.md](ARQUITETURA.md) e [SECURITY.md](SECURITY.md).

## Licença

GPL 2.0 ou mais nova. Projeto de fã, sem ligação com a CipSoft ou com o OBS.
