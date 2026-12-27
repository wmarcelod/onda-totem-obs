// O registro sai do computador fechado com uma chave publica (chave_registro.h): so quem tem a privada abre, e ela nao esta no
// filtro nem no site. A leitura ao vivo nao passa por aqui: o site precisa le-la, e cada etapa a mais atrasaria o aviso.
//
// Cada envio usa uma chave nova: ECDH P-256 entre um par feito na hora e a chave publica, SHA-256 do segredo com ROTULO na frente e a
// metade publica do par atras, e AES-256-GCM com nonce zero (a chave nunca se repete).
// Sai: "OTR1", os 64 bytes (X e Y) da metade publica do par, o texto cifrado e os 16 bytes da conferencia.
// Quem chama: plugin.cpp (arquivar). O teste que abre com a chave privada: testar_selo.cpp.
#pragma once
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <cstring>
#include <string>

namespace selo {
constexpr char MARCA[] = "OTR1", ROTULO[] = "onda-totem registro 1";
constexpr size_t SOBRA = 4 + 64 + 16;                // quanto o fechado tem a mais que o aberto

// o que foi aberto pelo BCrypt e fecha sozinho no fim
template <class T, NTSTATUS(WINAPI *F)(T)> struct Dono { T h = nullptr; ~Dono() { if (h) F(h); } operator T() const { return h; } T *operator&() { return &h; } };
inline NTSTATUS WINAPI fecha_algoritmo(BCRYPT_ALG_HANDLE a) { return BCryptCloseAlgorithmProvider(a, 0); }

// vazio se o Windows recusar alguma etapa: quem chama nao manda nada em claro no lugar
inline std::string fechar(const std::string &aberto, const unsigned char (&para)[64]) {
    struct { BCRYPT_ECCKEY_BLOB cabeca; unsigned char xy[64]; } deles{{BCRYPT_ECDH_PUBLIC_P256_MAGIC, 32}}, meu{};
    memcpy(deles.xy, para, 64); ULONG n = 0; unsigned char chave[32];
    {
        Dono<BCRYPT_ALG_HANDLE, fecha_algoritmo> ec; Dono<BCRYPT_KEY_HANDLE, BCryptDestroyKey> par, dele; Dono<BCRYPT_SECRET_HANDLE, BCryptDestroySecret> segredo;
        if (BCryptOpenAlgorithmProvider(&ec, BCRYPT_ECDH_P256_ALGORITHM, nullptr, 0) < 0 || BCryptGenerateKeyPair(ec, &par, 256, 0) < 0 || BCryptFinalizeKeyPair(par, 0) < 0
            || BCryptExportKey(par, nullptr, BCRYPT_ECCPUBLIC_BLOB, (PUCHAR)&meu, sizeof meu, &n, 0) < 0 || n != sizeof meu
            || BCryptImportKeyPair(ec, nullptr, BCRYPT_ECCPUBLIC_BLOB, &dele, (PUCHAR)&deles, sizeof deles, 0) < 0 || BCryptSecretAgreement(par, dele, &segredo, 0) < 0) return {};
        BCryptBuffer partes[] = {{(ULONG)sizeof BCRYPT_SHA256_ALGORITHM, KDF_HASH_ALGORITHM, (void *)BCRYPT_SHA256_ALGORITHM}, {(ULONG)sizeof ROTULO - 1, KDF_SECRET_PREPEND, (void *)ROTULO}, {64, KDF_SECRET_APPEND, meu.xy}};
        BCryptBufferDesc lista{BCRYPTBUFFER_VERSION, 3, partes};
        if (BCryptDeriveKey(segredo, BCRYPT_KDF_HASH, &lista, chave, sizeof chave, &n, 0) < 0 || n != sizeof chave) return {};
    }
    std::string s(SOBRA + aberto.size(), '\0'); memcpy(s.data(), MARCA, 4); memcpy(s.data() + 4, meu.xy, 64);
    Dono<BCRYPT_ALG_HANDLE, fecha_algoritmo> aes; Dono<BCRYPT_KEY_HANDLE, BCryptDestroyKey> k; unsigned char nonce[12] = {};
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO modo; BCRYPT_INIT_AUTH_MODE_INFO(modo); modo.pbNonce = nonce; modo.cbNonce = sizeof nonce; modo.pbTag = (PUCHAR)s.data() + s.size() - 16; modo.cbTag = 16;
    const bool foi = BCryptOpenAlgorithmProvider(&aes, BCRYPT_AES_ALGORITHM, nullptr, 0) >= 0 && BCryptSetProperty(aes, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM, sizeof BCRYPT_CHAIN_MODE_GCM, 0) >= 0
        && BCryptGenerateSymmetricKey(aes, &k, nullptr, 0, chave, sizeof chave, 0) >= 0
        && BCryptEncrypt(k, (PUCHAR)aberto.data(), (ULONG)aberto.size(), &modo, nullptr, 0, (PUCHAR)s.data() + 68, (ULONG)aberto.size(), &n, 0) >= 0 && n == aberto.size();
    SecureZeroMemory(chave, sizeof chave); return foi ? s : std::string();
}
}
