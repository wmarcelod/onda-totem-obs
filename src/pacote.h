// O que o arquivista guarda de cada onda e de cada minuto ate a hora calma, e como isso vira o corpo de um envio do registro.
// Fica aqui, fora do filtro, para ser testado sem o OBS (testar_pacote.cpp). Quem chama: plugin.cpp (ler, arquivar e configurar).
#pragma once
#include <atomic>
#include <cmath>
#include <string>

// A opcao "imagens" do filtro, com a hora em que foi ligada. Uma imagem so sai do computador se a opcao esta ligada na hora do
// envio e se foi tirada depois de ela ter sido ligada: desmarcar vale tambem para o que ja esperava na fila (ate 25 minutos, pela
// hora calma), e marcar de novo nao libera o que foi tirado antes. As horas sao as do relogio do OBS, em segundos, as dos quadros.
class Imagens {
    std::atomic<double> desde{0};                    // desde quando estao ligadas; negativo: desligadas
public:
    void permitir(bool sim, double agora) { if (sim != ativas()) desde = sim ? agora : -1; }
    bool ativas() const { return desde >= 0; }
    bool permite(double tirada) const { const double d = desde; return d >= 0 && tirada >= d; }
};

// Um envio a espera. leva: o registro de uma onda ou de uma leitura perdida, com a lista "shots" e as imagens; senao, o resumo de um minuto.
struct Pacote {
    double t; std::string dados; bool leva = true;   // t: a hora da onda ou do minuto. dados: o miolo do JSON, sem o comeco e sem o fim
    std::string tamanhos, fotos; double primeira = 0;     // "[ms a partir da onda,bytes]" de cada imagem; os JPEG, um apos o outro; a hora da mais antiga
    bool sem_pressa = false;                         // parte de uma sequencia: so vai quando nada mais pode ir, e e a primeira a sair se a fila encher

    void anexar(double tirada, const std::string &jpeg) {
        if (fotos.empty() || tirada < primeira) primeira = tirada;
        tamanhos += (tamanhos.empty() ? "[" : ",[") + std::to_string(std::lround((tirada - t) * 1000)) + "," + std::to_string(jpeg.size()) + "]"; fotos += jpeg;
    }
    // quanto o envio pesa sem o comeco (`quem`), contando as imagens: para o teto da fila e para o tempo que o envio leva
    size_t peso() const { return dados.size() + (leva ? sizeof(",\"shots\":[]") - 1 + tamanhos.size() : 0) + 2 + fotos.size(); }
    // O corpo do envio, montado de novo a cada tentativa: `quem` abre o JSON. As imagens so vao se a opcao as permite agora,
    // todas ou nenhuma: basta uma tirada antes de a opcao ser ligada para o envio ir so com o texto.
    std::string corpo(const std::string &quem, const Imagens &imagens) const {
        if (!leva) return quem + dados + "}\n";
        if (fotos.empty() || !imagens.permite(primeira)) return quem + dados + ",\"shots\":[]}\n";
        return quem + dados + ",\"shots\":[" + tamanhos + "]}\n" + fotos;
    }
};

// O proximo a mandar: o mais antigo que `cabe` na calma de agora, com as sequencias depois de todo o resto. fim: nenhum cabe.
// Assim um envio grande que espera uma calma maior nao segura os pequenos que chegaram depois.
template <class Fila, class Cabe> auto proximo(Fila &f, Cabe cabe) {
    for (bool sem_pressa : {false, true}) for (auto i = f.begin(); i != f.end(); ++i) if (i->sem_pressa == sem_pressa && cabe(*i)) return i;
    return f.end();
}
// O que sai quando a fila passa do teto: a sequencia mais antiga ou, sem nenhuma, o envio mais antigo.
template <class Fila> auto sobra(Fila &f) { for (auto i = f.begin(); i != f.end(); ++i) if (i->sem_pressa) return i; return f.begin(); }
