// O contrato entre a casca (casca.cpp, a DLL instalada, que nao muda) e o miolo, que pode ser o dela mesma ou uma versao mais nova
// que ela baixou. Quem ja instalou continua com este molde: campo novo so no fim, e nunca mudar a ordem ou o sentido dos de cima.
#pragma once
#include "obs_min.h"

typedef bool (*Toque)(obs_properties_t *, obs_property_t *, void *);
struct Nucleo {
    uint32_t tamanho, versao;
    void *(*criar)(obs_data_t *, obs_source_t *);
    void (*destruir)(void *);
    void (*configurar)(void *, obs_data_t *);
    void (*padroes)(obs_data_t *);
    obs_properties_t *(*opcoes)(void *, Toque);                           // os botoes chamam a casca, que devolve em `botao`
    bool (*botao)(void *, obs_properties_t *, const char *);
    void (*quadro)(void *);                                                // na thread de video do OBS
    bool (*ocupado)(void *);                                               // ha um totem por perto: nao e hora de trocar
};
extern "C" __declspec(dllexport) const Nucleo *onda_totem_nucleo();
