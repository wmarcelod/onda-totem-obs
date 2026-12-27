# Segurança

## Como relatar um problema

Se você achou algo que pode ser abusado (no filtro, no instalador, na atualização ou no site), **não abra uma issue com os detalhes**.
Use a aba **Security** deste repositório, em **Report a vulnerability**: o relato chega só a quem cuida do projeto. Se essa opção não
aparecer, abra uma issue dizendo apenas que quer relatar um problema de segurança, sem os detalhes, e combine por lá um contato
privado.

Diga a versão do filtro (aparece no fim das opções dele), o que você fez e o que aconteceu. Só a versão mais nova recebe correções;
quem tem a 1.2.0 ou mais nova a recebe sozinho.

Erros que não são de segurança (o filtro não lê, o aviso errou) vão como issue normal.

## O que o filtro faz no seu computador

- Roda dentro do OBS, como qualquer filtro de vídeo, e só olha a imagem que o OBS já está capturando.
- Não abre o jogo, não lê a memória dele, não envia teclas nem cliques e não grava vídeo.
- Fala com um único endereço, por HTTPS: o site para onde ele transmite (`totem.marcelod.com.br`). De lá também vem a atualização.
- Grava em dois lugares: a pasta onde foi instalado (`C:\ProgramData\obs-studio\plugins\onda-totem`) e
  `%LOCALAPPDATA%\onda-totem`, onde ficam as versões baixadas.

## O que sai do seu computador

Está descrito, campo por campo, em [O que é enviado](README.md#o-que-é-enviado) e em [ARQUITETURA.md](ARQUITETURA.md#4-a-mensagem).
Em resumo: só perto de um totem, a hora e o lado da próxima onda, os nomes das pessoas da sua party que aparecem na tela, com vida e
mana, e um desenho de 17 x 13 casas. Não vão vídeo, conversa nem coordenadas do mapa.

Duas coisas para saber antes de usar:

- **A página é pública.** Quem abrir a página da sala vê esses nomes enquanto alguém transmite.
- **A sala não tem senha.** Quem souber o nome da sala pode ver e também transmitir nela, inclusive uma leitura falsa. Escolha um nome
  que não seja óbvio e não o mostre em live. A página inicial, sem nome, só aceita quem recebeu um código.

Imagem só sai do computador no caso do [Registro](README.md#registro): só para salas que pedem, e só de uma onda em que o que o filtro
disse de alguém não bateu com o que aconteceu. São três imagens pequenas da janela do jogo, que ficam no servidor por 14 dias e não
aparecem em página nenhuma. Há uma opção no filtro para não mandar: desmarcada, nenhuma imagem sai mais, nem as que esperavam na fila.

## Como uma atualização é conferida

O filtro se atualiza sozinho, e por isso cada versão nova é conferida antes de rodar. O caminho, que está em
[`src/casca.cpp`](src/casca.cpp):

1. Ao abrir o OBS e a cada 30 minutos, o filtro lê do site o número da versão mais nova.
2. Se for maior que a dele, baixa o arquivo da versão (no máximo 8 MB).
3. Confere a **assinatura** do arquivo: ECDSA P-256 sobre o SHA-256 do conteúdo, com a chave pública que está em
   [`src/chave.h`](src/chave.h) e vai dentro da DLL instalada. A chave privada fica só com o autor, fora do site e fora deste
   repositório.
4. O **número da versão faz parte do que é assinado**, e precisa ser o mesmo que o site anunciou e o mesmo que o arquivo diz de si. Um
   arquivo antigo, mesmo com assinatura boa, não passa por novo.
5. Só então grava o arquivo em `%LOCALAPPDATA%\onda-totem`, confere de novo o que foi gravado e o carrega, mantendo o arquivo preso
   entre a conferência e a carga, para que ninguém o troque no meio. As DLLs de que ele depende só são procuradas na pasta do OBS e na
   do Windows.
6. A troca acontece sem fechar o OBS, só depois de 60 segundos sem totem por perto.
7. Se a versão nova derrubar o OBS duas vezes no primeiro minuto, ela não é mais aberta e fica valendo a anterior.

O que isso garante: quem controlar o site, ou a rede entre você e ele, **não consegue fazer o filtro rodar um código que o autor não
assinou**. O máximo que consegue é não entregar a versão nova.

O que isso não cobre: se a chave privada do autor for roubada, quem a tiver pode assinar uma versão. Para desligar a atualização,
desmarque **Atualizar sozinho** no filtro; aí só muda de versão quem instalar de novo.

## O instalador

O `onda-totem-instalar.exe` e o `onda-totem-obs.zip` **não têm assinatura de código do Windows**, e por isso o Windows mostra o aviso
azul na primeira vez. Baixe só da [página de versões](../../releases) deste repositório. Para conferir que o arquivo é o mesmo que foi
publicado, compare o SHA-256 dele com o que o GitHub mostra ao lado de cada arquivo da versão:

```powershell
Get-FileHash .\onda-totem-instalar.exe -Algorithm SHA256
```

O instalador roda sem pedir permissão de administrador (só pede se a cópia antiga foi posta por um administrador), copia um único
arquivo e não instala serviço, não muda o registro e não fica rodando.

Quem preferir não abrir um programa pode copiar a pasta do ZIP, ou compilar o código: veja [Compilar](README.md#compilar).
