// O que o registro diz do computador: o que ele e (`ficha`) e como esteve no ultimo minuto (`minuto`). Serve para separar um erro de
// leitura de um computador sem folga: placa de video cheia, processador lento, OBS perdendo quadros, rede ruim.
// Nao vai: nome do computador, da conta ou da rede, enderecos, numeros de serie, programas abertos.
// Quem usa: plugin.cpp (arquivar), na thread do registro. O que nao da para medir sai como null ou de fora.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

std::string so_texto(const std::string &s);          // sem aspas, barras invertidas e controles: pode ir entre aspas no JSON

class Maquina {
public:
    Maquina(); ~Maquina();
    // o que nao muda durante a hunt: Windows, processador, memoria, placas, telas, energia, rede e os ajustes do OBS
    std::string ficha();
    // desde a chamada anterior. linhas: as threads do filtro, para o tempo de processador de cada uma
    std::string minuto(const std::vector<void *> &linhas);
    // de quem e a janela da frente: "jogo", "obs", "outra" ou "nenhuma"
    static const char *na_frente();
private:
    struct Dentro; std::unique_ptr<Dentro> d;
};
