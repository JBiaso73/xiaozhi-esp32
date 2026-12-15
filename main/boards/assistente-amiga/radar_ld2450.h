#ifndef _ASSISTENTE_RADAR_LD2450_H_
#define _ASSISTENTE_RADAR_LD2450_H_

// Leitura dos quadros do radar HLK-LD2450 (24 GHz, até 3 pessoas).
// Só contas: nada de UART nem FreeRTOS aqui, para poder testar no PC
// (ver assistente/testes/teste_radar.cc).
//
// Quadro de dados (30 bytes, 256000 baud, enviado ~10 vezes por segundo):
//   AA FF 03 00 | alvo 1 (8 bytes) | alvo 2 | alvo 3 | 55 CC
// Cada alvo: x, y, velocidade e resolução, 2 bytes cada (little endian).
//   x, y (mm) e velocidade (cm/s): bit 15 ligado = positivo, desligado = negativo;
//   o valor é o que sobra nos outros 15 bits.
// Alvo com os 8 bytes zerados = ninguém naquela vaga.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace assistente::radar {

struct Alvo {
    bool valido = false;
    int x_mm = 0;          // lateral: negativo à esquerda do radar
    int y_mm = 0;          // distância à frente do radar
    int velocidade_cms = 0;
    int distancia_mm = 0;  // em linha reta até o radar
};

struct Quadro {
    Alvo alvos[3];
    int quantidade = 0;  // alvos válidos
    int mais_perto_mm = 0;  // 0 se não há ninguém
};

inline int ValorComSinal(uint16_t bruto) {
    const int valor = bruto & 0x7FFF;
    return (bruto & 0x8000) ? valor : -valor;
}

// Monta os quadros a partir dos bytes que chegam da UART, em qualquer tamanho de pedaço.
class Leitor {
public:
    // Devolve true quando completou um quadro válido (disponível em Ultimo()).
    bool Byte(uint8_t b) {
        if (pos_ < 4) {
            // Procura o cabeçalho AA FF 03 00, recomeçando se algo não bater.
            static constexpr uint8_t kCabecalho[4] = {0xAA, 0xFF, 0x03, 0x00};
            if (b == kCabecalho[pos_]) {
                buf_[pos_++] = b;
            } else {
                pos_ = (b == kCabecalho[0]) ? 1 : 0;
                if (pos_ == 1) buf_[0] = b;
            }
            return false;
        }
        buf_[pos_++] = b;
        if (pos_ < kTamanho) {
            return false;
        }
        pos_ = 0;
        if (buf_[28] != 0x55 || buf_[29] != 0xCC) {
            ++descartados_;
            return false;
        }
        Decodificar();
        ++quadros_;
        return true;
    }

    const Quadro& Ultimo() const { return ultimo_; }
    uint32_t Quadros() const { return quadros_; }
    uint32_t Descartados() const { return descartados_; }

private:
    static constexpr size_t kTamanho = 30;

    void Decodificar() {
        Quadro q;
        for (int i = 0; i < 3; ++i) {
            const uint8_t* p = &buf_[4 + i * 8];
            bool zerado = true;
            for (int k = 0; k < 8; ++k) {
                if (p[k] != 0) zerado = false;
            }
            Alvo& a = q.alvos[i];
            if (zerado) {
                continue;
            }
            auto u16 = [p](int k) { return static_cast<uint16_t>(p[k] | (p[k + 1] << 8)); };
            a.valido = true;
            a.x_mm = ValorComSinal(u16(0));
            a.y_mm = ValorComSinal(u16(2));
            a.velocidade_cms = ValorComSinal(u16(4));
            a.distancia_mm = static_cast<int>(std::lround(std::sqrt(
                static_cast<double>(a.x_mm) * a.x_mm + static_cast<double>(a.y_mm) * a.y_mm)));
            ++q.quantidade;
            if (q.mais_perto_mm == 0 || a.distancia_mm < q.mais_perto_mm) {
                q.mais_perto_mm = a.distancia_mm;
            }
        }
        ultimo_ = q;
    }

    uint8_t buf_[kTamanho] = {};
    size_t pos_ = 0;
    Quadro ultimo_;
    uint32_t quadros_ = 0;
    uint32_t descartados_ = 0;
};

// Decide se há alguém no ambiente, sem piscar: aparece logo no primeiro
// quadro com alguém, e só some depois de "segurar_ms" sem ninguém.
class Presenca {
public:
    explicit Presenca(int64_t segurar_ms = 30000) : segurar_ms_(segurar_ms) {}

    // Devolve true se o estado (presente/ausente) mudou com este quadro.
    bool Atualizar(const Quadro& q, int64_t agora_ms) {
        if (q.quantidade > 0) {
            ultimo_visto_ms_ = agora_ms;
            if (q.quantidade > max_alvos_) max_alvos_ = q.quantidade;
            // Alguém se mexendo de verdade (não só respirando parado).
            for (const auto& a : q.alvos) {
                if (a.valido && std::abs(a.velocidade_cms) >= 10) {
                    ultimo_movimento_ms_ = agora_ms;
                }
            }
        }
        const bool agora = ultimo_visto_ms_ >= 0 && agora_ms - ultimo_visto_ms_ < segurar_ms_;
        if (agora != presente_) {
            presente_ = agora;
            if (agora) ++entradas_;
            return true;
        }
        return false;
    }

    bool Presente() const { return presente_; }
    int64_t UltimoVistoMs() const { return ultimo_visto_ms_; }
    int64_t UltimoMovimentoMs() const { return ultimo_movimento_ms_; }
    // Contadores desde a última leitura (zerados ao ler).
    int TirarEntradas() { int e = entradas_; entradas_ = 0; return e; }
    int TirarMaxAlvos() { int m = max_alvos_; max_alvos_ = 0; return m; }

private:
    int64_t segurar_ms_;
    bool presente_ = false;
    int64_t ultimo_visto_ms_ = -1;
    int64_t ultimo_movimento_ms_ = -1;
    int entradas_ = 0;
    int max_alvos_ = 0;
};

}  // namespace assistente::radar

#endif
