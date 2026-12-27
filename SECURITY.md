# Segurança

Se achar uma falha que alguém possa abusar, não coloque os detalhes em uma issue. Use a aba Security, em Report a vulnerability. Se essa
opção não aparecer, abra uma issue dizendo só que quer falar de segurança e a gente combina por onde.

Mande a versão do filtro, que aparece no fim das opções dele, e o que você fez. Só a última versão recebe correção.

## O que o filtro faz no computador

Roda dentro do OBS e só olha a imagem que ele captura. Não abre o jogo, não lê a memória e não manda tecla nem clique.

Só fala com `totem.marcelod.com.br`, por HTTPS, e a atualização vem de lá também. Grava na pasta onde foi instalado e em
`%LOCALAPPDATA%\onda-totem`, onde ficam as versões baixadas.

O que ele envia está no [README](README.md#o-que-é-enviado). A página é pública e a sala não tem senha: quem souber o nome consegue ver, e
consegue mandar leitura falsa. Não mostre o nome da sala em live.

## Atualização

O filtro baixa a versão nova sozinho, e antes de usar confere a assinatura (ECDSA P-256, com a chave pública de `src/chave.h`). O número da
versão também é assinado, então não dá para passar uma versão velha como nova. O arquivo é conferido de novo depois de gravado no disco, e
fica travado até ser carregado.

Quem invadir o site ou a rede não consegue fazer o filtro rodar outro código, só consegue impedir a atualização. Se a minha chave privada
for roubada, aí consegue. Ela não fica no site nem no GitHub.

A troca só acontece depois de 60 segundos sem totem por perto. Se a versão nova derrubar o OBS duas vezes no primeiro minuto, ele volta para a
anterior. Para desligar, desmarque Atualizar sozinho.

## Instalador

O exe e o ZIP não têm assinatura do Windows, por isso aparece o aviso. Baixe só da [página de versões](../../releases). Para conferir se o arquivo é
o mesmo, compare com o SHA-256 que o GitHub mostra:

```powershell
Get-FileHash .\onda-totem-instalar.exe -Algorithm SHA256
```

Ele copia um arquivo e termina. Só pede administrador se a versão antiga foi instalada por um.
