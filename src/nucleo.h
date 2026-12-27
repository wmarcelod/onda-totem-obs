// O contrato entre a casca (casca.cpp, a DLL instalada, que nao muda) e o miolo, que pode ser o dela mesma ou uma versao mais nova
// que ela baixou. Quem ja instalou continua com este molde: campo novo so no fim, e nunca mudar a ordem ou o sentido dos de cima.
// plugin.cpp preenche a tabela e a entrega por onda_totem_nucleo(); casca.cpp chama as funcoes dela quando o OBS pede.
#pragma once
#include "obs_min.h"

typedef bool (*Toque)(obs_properties_t *, obs_property_t *, void *);      // a funcao da casca que o OBS chama quando um botao das opcoes e apertado
struct Nucleo {
    // tamanho: sizeof(Nucleo) de quem preencheu; a casca recusa um menor que o dela. versao: X.Y.Z como X * 1000000 + Y * 1000 + Z
    uint32_t tamanho, versao;
    void *(*criar)(obs_data_t *, obs_source_t *);                         // um filtro novo, com os ajustes e a fonte; devolve o que as outras funcoes recebem
    void (*destruir)(void *);
    void (*configurar)(void *, obs_data_t *);                             // os ajustes mudaram
    void (*padroes)(obs_data_t *);                                        // os valores de fabrica dos ajustes
    obs_properties_t *(*opcoes)(void *, Toque);                           // os botoes chamam a casca, que devolve em `botao`
    bool (*botao)(void *, obs_properties_t *, const char *);             // um botao foi apertado; recebe o nome dele
    void (*quadro)(void *);                                                // na thread de video do OBS
    bool (*ocupado)(void *);                                               // ha um totem por perto: nao e hora de trocar
};
extern "C" __declspec(dllexport) const Nucleo *onda_totem_nucleo();      // a casca procura esta funcao, pelo nome, na versao que baixou
