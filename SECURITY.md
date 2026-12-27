# Segurança

Para relatar uma falha, use Report a vulnerability na aba Security. Se a opção não aparecer, abra uma issue sem os detalhes. Informe a versão do
filtro e como reproduzir. Só a última versão recebe correção.

## Acesso

O filtro roda dentro do OBS e lê só a imagem capturada. Não abre o processo do jogo e não envia tecla nem clique.

- Rede: só `totem.marcelod.com.br`, por HTTPS.
- Disco: a pasta de instalação e `%LOCALAPPDATA%\onda-totem`.
- Dados enviados: ver o [README](README.md#o-que-é-enviado).

A sala não tem senha. Quem souber o nome vê a pt e pode mandar leitura falsa.

## Registro

Cada envio do registro é fechado no computador com ECDH P-256 e AES-256-GCM (`src/selo.h`), com uma chave nova por envio e a chave pública de
`src/chave_registro.h`. A privada não fica no site nem no GitHub. O servidor anota a sala, a hora,
o tamanho, a versão do filtro e quem mandou.

A leitura ao vivo não usa isso: o servidor precisa ler para juntar as transmissões.

## Atualização

1. Baixa a versão nova de `totem.marcelod.com.br`, ao abrir o OBS e a cada 30 minutos.
2. Confere a assinatura ECDSA P-256 com a chave pública de `src/chave.h`. O número da versão faz parte do que é assinado.
3. Grava no disco, confere de novo e mantém o arquivo travado até carregar.
4. Troca depois de 60 s sem totem por perto.
5. Se o OBS cair duas vezes no primeiro minuto, volta para a versão anterior.

Sem a chave privada, quem controlar o site ou a rede só consegue impedir a atualização. A chave não fica no site nem no GitHub.

Para desligar, desmarque Atualizar sozinho.

## Instalador

O exe e o ZIP não têm assinatura do Windows. Baixe da [página de versões](../../releases) e compare o SHA-256 com o que o GitHub mostra:

```powershell
Get-FileHash .\onda-totem-instalar.exe -Algorithm SHA256
```

Ele copia a DLL e termina. Só pede administrador se a versão antiga foi instalada por um.
