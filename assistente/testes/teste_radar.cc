// Teste do leitor do radar LD2450, roda no PC (não precisa da placa):
//   g++ -std=c++17 -Wall -Wextra -I main/boards/assistente-amiga assistente/testes/teste_radar.cc -o /tmp/teste_radar
//   /tmp/teste_radar
#include "radar_ld2450.h"

#include <cstdio>
#include <vector>

using namespace assistente::radar;

static int falhas = 0;
#define CONFERE(cond)                                                     \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::printf("FALHOU linha %d: %s\n", __LINE__, #cond);        \
            ++falhas;                                                     \
        }                                                                 \
    } while (0)

// Exemplo da folha de dados da Hi-Link: alvo 1 em x = -782 mm, y = 1713 mm,
// velocidade -16 cm/s, resolução 360 mm; alvos 2 e 3 vazios.
static std::vector<uint8_t> QuadroExemplo() {
    return {0xAA, 0xFF, 0x03, 0x00,
            0x0E, 0x03, 0xB1, 0x86, 0x10, 0x00, 0x68, 0x01,
            0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0,
            0x55, 0xCC};
}

int main() {
    // 1) Quadro da folha de dados
    {
        Leitor l;
        int completos = 0;
        for (uint8_t b : QuadroExemplo()) completos += l.Byte(b);
        CONFERE(completos == 1);
        const Quadro& q = l.Ultimo();
        CONFERE(q.quantidade == 1);
        CONFERE(q.alvos[0].valido);
        CONFERE(q.alvos[0].x_mm == -782);
        CONFERE(q.alvos[0].y_mm == 1713);
        CONFERE(q.alvos[0].velocidade_cms == -16);
        CONFERE(q.alvos[0].distancia_mm == 1883);
        CONFERE(!q.alvos[1].valido && !q.alvos[2].valido);
        CONFERE(q.mais_perto_mm == 1883);
    }
    // 2) Lixo antes, cabeçalho repetido (AA AA FF ...) e quadro com final errado
    {
        Leitor l;
        std::vector<uint8_t> fluxo = {0x12, 0xAA, 0x00, 0xAA};
        auto q = QuadroExemplo();
        fluxo.insert(fluxo.end(), q.begin(), q.end());  // começa com AA: tem que achar
        auto ruim = QuadroExemplo();
        ruim[29] = 0x00;
        fluxo.insert(fluxo.end(), ruim.begin(), ruim.end());
        fluxo.insert(fluxo.end(), q.begin(), q.end());
        int completos = 0;
        for (uint8_t b : fluxo) completos += l.Byte(b);
        CONFERE(completos == 2);
        CONFERE(l.Descartados() == 1);
    }
    // 3) Presença: aparece na hora, some só depois de 30 s sem ninguém
    {
        Leitor l;
        for (uint8_t b : QuadroExemplo()) l.Byte(b);
        Quadro alguem = l.Ultimo();
        Quadro vazio;
        Presenca p(30000);
        CONFERE(!p.Atualizar(vazio, 0));
        CONFERE(!p.Presente());
        CONFERE(p.Atualizar(alguem, 1000));  // mudou: entrou
        CONFERE(p.Presente());
        CONFERE(p.UltimoMovimentoMs() == 1000);  // 16 cm/s conta como movimento
        CONFERE(!p.Atualizar(vazio, 20000));
        CONFERE(p.Presente());
        CONFERE(p.Atualizar(vazio, 31001));  // mudou: saiu
        CONFERE(!p.Presente());
        CONFERE(p.TirarEntradas() == 1);
        CONFERE(p.TirarEntradas() == 0);
        CONFERE(p.TirarMaxAlvos() == 1);
    }
    // 4) Valores com sinal
    CONFERE(ValorComSinal(0x8000 + 250) == 250);
    CONFERE(ValorComSinal(250) == -250);
    CONFERE(ValorComSinal(0) == 0);

    if (falhas == 0) std::printf("OK: todos os testes do radar passaram\n");
    return falhas == 0 ? 0 : 1;
}
