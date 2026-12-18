// =============================================================================
//  Caixa da Sophia v3 — "Seixo"  (JDB Teck)
//
//  Uma forma só, de revolução (como um seixo em pé), dividida em linhas
//  horizontais: o corpo embaixo, a cabeça que gira (com a tela) e a tampa do
//  topo (onde fica o sensor de toque).
//
//  O que mudou em relação à v1/v2:
//   - A cabeça é uma peça só e se apoia na borda do corpo (não fica "pendurada"
//     no servo): firme e alinhada. O servo só gira.
//   - Nenhum parafuso difícil: tudo é apertado por cima, pela abertura do topo.
//     A tampa do topo prende com 3 pares de ímãs de neodímio 6 x 2 mm.
//   - Passagem de fios larga (16 x 14 mm), com folga para os conectores.
//   - Chave liga/desliga redonda (furo de 16 mm) e entrada USB-C atrás.
//   - Paredes cheias de 2,4 mm e nenhuma face visível com balanço maior que
//     ~45 graus: imprime sem suporte e sem precisar de massa.
//
//  Peças: corpo, deck (prato do servo), cabeca, tampa, 2 espaçadores.
//  Como usar: confira as MEDIDAS abaixo, escolha a peça em "parte", F6 e F7.
//  Todas as medidas em milímetros.
// =============================================================================

parte = "montagem";   // montagem, corpo, deck, cabeca, tampa, espacadores

/* [Impressora] */
folga = 0.3;
$fn = 96;
fn_seixo = 180;

/* [Forma do seixo] */
R = 54;               // raio máximo (diâmetro 108)
zc = 52;              // altura do ponto mais largo
A1 = 70; n1 = 2.4;    // metade de baixo
A2 = 95; n2 = 2.6;    // metade de cima
z_topo = 144.5;       // topo achatado (diâmetro ~38): área do toque
parede = 2.4;

/* [Divisões] */
z_borda = 66;         // onde a cabeça se apoia no corpo
z_coroa = 136;        // onde começa a tampa do topo
deck_esp = 3;
z_deck = 61;          // face de baixo do deck (o servo encosta aqui)
piso_cab = 5;         // piso da cabeça (z_borda até z_borda + piso_cab)

/* [Placa perfurada com o ESP32] */
placa_x = 70; placa_y = 50;
placa_furo_margem = 3;
placa_altura = 16;    // pinos de apoio (alto-falante embaixo da placa)
piso = 2.4;           // fundo do corpo

/* [Alto-falante e microfone] */
af_d = 40;
mic_placa_d = 15;
z_mic = 46;           // microfone na frente do corpo

/* [Servo SG90] */
sv_corpo_x = 12.4; sv_corpo_y = 22.8; sv_corpo_z = 22.7;
sv_eixo = 5.9; sv_furos = 27.8; sv_aba_topo = 18.4;
sv_cupula_d = 12.4;
sv_lobo_d = 8; sv_lobo_dist = 8.5;

/* [Tela GC9A01 (aba dos pinos para BAIXO)] */
z_tela = 104;         // centro da tela
tela_inclina = 14;    // graus para trás (fica de frente para quem está sentado)
faceta_d = 46;        // área plana em volta da tela
tela_janela_d = 33.6;
tela_pcb_d = 38;
tela_esp = 4.5;       // vidro + placa
tela_aba_x = 14; tela_aba_y = 7.5;
esp_placa_tela = 1.6; // plástico na frente da tela

/* [Sensor de toque TTP223 (embaixo da tampa)] */
toque_x = 24.5; toque_y = 24.5;
pele_toque = 1.2;

/* [Chave e USB-C (atrás)] */
chave_furo_d = 16.3;  // chave gangorra redonda (corpo de 16 mm)
chave_aba_d = 21;     // diâmetro da borda da frente da chave
chave_painel = 2.0;   // espessura onde as travas da chave prendem
ang_chave = 108;      // 90 = atrás; 108 = atrás, um pouco à esquerda
ang_usb = 72;
z_traseira = 36;
usb_x = 9.6; usb_z = 3.8; usb_painel = 1.2;

/* [Fios, giro e retenção da cabeça] */
giro_max = 35;        // o programa limita a 35 graus para cada lado
fio_r1 = 16; fio_r2 = 30;   // janela dos fios (raios)
fio_ang = 20;               // meia largura angular da janela na cabeça
ret_r = 18; ret_ang = 22;   // parafusos de retenção (M3 + arruela)
espacador_d = 5;
ima_d = 6.2; ima_h = 2.2;   // ímãs de neodímio 6 x 2 mm (com folga)
abertura_r = 22.5;          // abertura do topo da cabeça (diâmetro 45)
ima_r = 26.5;               // raio onde ficam os ímãs

/* [Gravação embaixo] */
gravacao = "SOPHIA  JDB TECK";
serie = "No 0000001-A";

// ======================================================= forma e utilidades
function raio(z) = z <= zc
    ? R * pow(max(0, 1 - pow((zc - z) / A1, n1)), 1 / n1)
    : R * pow(max(0, 1 - pow((z - zc) / A2, n2)), 1 / n2);
function inclin(z) = atan((raio(z - 0.5) - raio(z + 0.5)) / 1);   // graus, para trás
pontos = [for (z = [0 : 0.5 : z_topo]) [raio(z), z]];

module perfil() polygon(concat([[-20, 0]], [[raio(0), 0]], pontos, [[raio(z_topo), z_topo], [-20, z_topo]]));
module seixo() rotate_extrude($fn = fn_seixo) intersection() { perfil(); translate([0, -1]) square([100, 200]); }
module seixo_dentro() rotate_extrude($fn = fn_seixo) intersection() { offset(r = -parede) perfil(); translate([0, -1]) square([100, 200]); }
module faixa(z0, z1) translate([-150, -150, z0]) cube([300, 300, z1 - z0]);
module tubo(r1, r2, h) difference() { cylinder(r = r2, h = h); translate([0, 0, -1]) cylinder(r = r1, h = h + 2); }
module arco(r1, r2, a0, a1, h) {   // fatia de anel com pontas arredondadas
    w = (r2 - r1) / 2; rm = (r1 + r2) / 2;
    for (a = [a0 : 2 : a1 - 0.01]) hull() {
        rotate([0, 0, a]) translate([rm, 0, 0]) cylinder(r = w, h = h, $fn = 32);
        rotate([0, 0, min(a + 2, a1)]) translate([rm, 0, 0]) cylinder(r = w, h = h, $fn = 32);
    }
}

// servo (eixo na origem, corpo para trás = +y)
z_servo_base = z_deck - sv_corpo_z;
sv_centro_y = sv_corpo_y / 2 - sv_eixo;
placa_furos = [for (sx = [-1, 1], sy = [-1, 1])
    [sx * (placa_x / 2 - placa_furo_margem), sy * (placa_y / 2 - placa_furo_margem)]];
deck_r = raio(z_deck + deck_esp) - parede - folga;
lug_ang = [0, 135, 225];
lug_r = deck_r - 4.5;

// plano da tela: origem no centro da faceta, +z para fora, +y para cima
t_tela = tela_inclina;
prof_faceta = (faceta_d / 2) * (faceta_d / 2) / (2 * raio(z_tela)) + 0.6;   // flecha da curva + margem
P_tela = [0, -raio(z_tela), z_tela];
n_tela = [0, -cos(t_tela), sin(t_tela)];
C_tela = P_tela - prof_faceta * n_tela;
module no_plano_tela() translate(C_tela) rotate([90 - t_tela, 0, 0]) children();

// traseira (chave e USB): eixo radial horizontal no ângulo a
module na_traseira(a, prof) rotate([0, 0, a]) translate([raio(z_traseira) - prof, 0, z_traseira]) rotate([0, 90, 0]) children();

// ======================================================================= CORPO
module corpo() {
    difference() {
        union() {
            difference() {
                intersection() { seixo(); faixa(0, z_borda); }
                intersection() { seixo_dentro(); faixa(piso, z_borda + 1); }
            }
            intersection() {
                seixo();
                union() {
                    // apoio do deck: anel com rampa de 45 graus (imprime sem suporte)
                    difference() {
                        translate([0, 0, z_deck - 8]) cylinder(r = 80, h = 8);
                        translate([0, 0, z_deck - 8 - 0.01]) cylinder(r1 = deck_r + 6, r2 = deck_r - 2, h = 8 + 0.02);
                    }
                    // torres dos parafusos do deck
                    for (a = lug_ang) rotate([0, 0, a]) translate([lug_r, 0, 0]) hull() {
                        translate([0, 0, z_deck - 9]) cylinder(d = 9, h = 9);
                        translate([6, 0, z_deck - 21]) cylinder(d = 1, h = 1);
                    }
                    // pinos da placa perfurada
                    for (p = placa_furos) translate([p[0], p[1], 0]) cylinder(d = 6, h = piso + placa_altura);
                    // anel do alto-falante
                    tubo(af_d / 2 + folga, af_d / 2 + folga + 1.6, piso + 3);
                    // anel de encaixe do microfone (por dentro da frente)
                    rotate([0, 0, -90]) translate([raio(z_mic) - parede - 1.5, 0, z_mic]) rotate([0, 90, 0])
                        tubo(mic_placa_d / 2 + folga, mic_placa_d / 2 + folga + 1.2, 1.5 + parede);
                    // reforço onde entram a chave e o USB-C
                    na_traseira(ang_chave, 1.6 + chave_painel) cylinder(d = chave_aba_d + 8, h = 20);
                    na_traseira(ang_usb, 1.2 + usb_painel) cylinder(d = 20, h = 20);
                }
            }
        }
        // grade do som
        for (x = [-16 : 4.2 : 16], y = [-16 : 3.64 : 16]) {
            dx = (round(y / 3.64) % 2 == 0) ? 0 : 2.1;
            if (norm([x + dx, y]) < af_d / 2 - 4) translate([x + dx, y, -1]) cylinder(d = 2.6, h = piso + 2, $fn = 6);
        }
        // furos dos pinos da placa e dos parafusos do deck
        for (p = placa_furos) translate([p[0], p[1], piso]) cylinder(d = 2.0, h = placa_altura + 1);
        for (a = lug_ang) rotate([0, 0, a]) translate([lug_r, 0, z_deck - 9]) cylinder(d = 2.6, h = 10);
        // furinho do microfone
        rotate([0, 0, -90]) translate([raio(z_mic) - 6, 0, z_mic]) rotate([0, 90, 0]) cylinder(d = 2.5, h = 12);
        // chave: faceta plana + furo
        na_traseira(ang_chave, 1.6) cylinder(d = chave_aba_d + 2, h = 20);
        na_traseira(ang_chave, 10) cylinder(d = chave_furo_d, h = 20);
        // USB-C: faceta + rasgo
        na_traseira(ang_usb, 1.2) cylinder(d = 16, h = 20);
        na_traseira(ang_usb, 10) hull() for (s = [-1, 1]) translate([0, s * (usb_x - usb_z) / 2, 0]) cylinder(d = usb_z, h = 20);
        // pezinhos de borracha e gravação
        for (a = [0 : 90 : 270]) rotate([0, 0, a]) translate([raio(0) - 9, 0, -0.01]) cylinder(d = 10.6, h = 0.8);
        translate([0, 19, -0.01]) mirror([1, 0, 0]) linear_extrude(0.6)
            text(gravacao, size = 4.2, halign = "center", valign = "center", font = "Liberation Sans:style=Bold");
        translate([0, 24.8, -0.01]) mirror([1, 0, 0]) linear_extrude(0.6)
            text(serie, size = 3.2, halign = "center", valign = "center", font = "Liberation Sans");
    }
}

// ======================================================================= DECK
// Prato que segura o servo e fecha o corpo. Imprime de cabeça para baixo.
module deck() {
    difference() {
        union() {
            translate([0, 0, z_deck]) cylinder(r = deck_r, h = deck_esp);
            // pinos do servo (descem até as abas)
            for (s = [-1, 1]) translate([0, sv_centro_y + s * sv_furos / 2, z_servo_base + sv_aba_topo])
                cylinder(d = 4.8, h = z_deck - (z_servo_base + sv_aba_topo) + 0.01);
            // torres dos parafusos de retenção da cabeça
            for (s = [-1, 1]) rotate([0, 0, s * ret_ang]) translate([ret_r, 0, z_deck - 6]) cylinder(d = 7.5, h = 6.01);
        }
        // engrenagem e ressalto do servo
        translate([0, 0, z_deck - 1]) hull() {
            cylinder(d = sv_cupula_d + 1, h = deck_esp + 2);
            translate([0, sv_lobo_dist, 0]) cylinder(d = sv_lobo_d + 1, h = deck_esp + 2);
        }
        for (s = [-1, 1]) translate([0, sv_centro_y + s * sv_furos / 2, z_servo_base + sv_aba_topo - 1]) cylinder(d = 1.8, h = 6);
        // janela dos fios: arco que acompanha o giro
        translate([0, 0, z_deck - 1]) arco(fio_r1, fio_r2, 180 - fio_ang - giro_max - 6, 180 + fio_ang + giro_max + 6, deck_esp + 2);
        // retenção (M3 autoatarraxante)
        for (s = [-1, 1]) rotate([0, 0, s * ret_ang]) translate([ret_r, 0, z_deck - 7]) cylinder(d = 2.6, h = 12);
        // parafusos do deck (M3 escareado)
        for (a = lug_ang) rotate([0, 0, a]) translate([lug_r, 0, z_deck - 1]) {
            cylinder(d = 3.4, h = deck_esp + 2);
            translate([0, 0, 1 + deck_esp - 1.7]) cylinder(d1 = 3.4, d2 = 6.6, h = 1.71);
        }
    }
}

// ====================================================================== CABEÇA
// Uma peça só: casca, piso que recebe o braço do servo e frente com a tela.
// Imprime em pé, com o piso na mesa.
module cabeca() {
    difference() {
        union() {
            difference() {
                intersection() { seixo(); faixa(z_borda, z_coroa); }
                intersection() { seixo_dentro(); faixa(z_borda - 1, z_coroa + 1); }
            }
            // piso
            intersection() { seixo(); translate([0, 0, z_borda]) cylinder(r = 80, h = piso_cab); }
            // placa atrás da faceta da tela, trilhos e batente (só dentro da faixa da cabeça)
            intersection() {
                seixo(); faixa(z_borda, z_coroa);
                no_plano_tela() union() {
                    translate([0, 0, -esp_placa_tela]) cylinder(d = faceta_d + 12, h = 30);
                    suporte_tela();
                }
            }
            // borda de cima engrossada por dentro (rampa de 45 graus) para os ímãs
            difference() {
                intersection() { seixo(); faixa(z_coroa - (46 - abertura_r), z_coroa); }
                translate([0, 0, z_coroa - (46 - abertura_r) - 0.01]) cylinder(r1 = 46, r2 = abertura_r, h = 46 - abertura_r + 0.02);
            }
        }
        // ímãs na borda de cima
        for (a = [90, 210, 330]) rotate([0, 0, a]) translate([raio_ima(), 0, z_coroa - ima_h]) cylinder(d = ima_d, h = ima_h + 0.01);
        // faceta, janela (com chanfro) da tela
        no_plano_tela() {
            cylinder(d1 = faceta_d, d2 = faceta_d + 80, h = 40);   // faceta com borda chanfrada a 45 graus
            translate([0, 0, -10]) cylinder(d = tela_janela_d, h = 20);
            translate([0, 0, -0.8]) cylinder(d1 = tela_janela_d, d2 = tela_janela_d + 1.6, h = 0.81);
        }
        // braço reto do SG90 por baixo do piso (folga vertical: a cabeça apoia na borda)
        translate([0, 0, z_borda - 0.01]) {
            translate([-3.5, -18.8, 0]) cube([7, 37.6, 3.5]);
            cylinder(d = 8.6, h = 3.5);
        }
        translate([0, 0, z_borda - 1]) cylinder(d = 6, h = piso_cab + 2);   // acesso ao parafuso do braço
        // fendas da retenção (as duas viram um arco só)
        translate([0, 0, z_borda - 1]) arco(ret_r - (espacador_d / 2 + 0.4), ret_r + (espacador_d / 2 + 0.4),
                                            -ret_ang - giro_max - 7, ret_ang + giro_max + 7, piso_cab + 2);
        // janela dos fios
        translate([0, 0, z_borda - 1]) arco(fio_r1, fio_r2, 180 - fio_ang, 180 + fio_ang, piso_cab + 2);
    }
}

function raio_ima() = ima_r;

module modulo_tela() {   // tela GC9A01 com a aba dos pinos para baixo (local)
    translate([0, 0, -esp_placa_tela - folga - tela_esp]) {
        cylinder(d = tela_pcb_d, h = tela_esp);
        translate([-tela_aba_x / 2, -tela_pcb_d / 2 - tela_aba_y, 0]) cube([tela_aba_x, tela_aba_y + 5, 1.6]);
        // pinos com conectores Dupont para trás
        translate([-9, -tela_pcb_d / 2 - tela_aba_y + 1, -16]) cube([18, 3, 16]);
    }
}

module suporte_tela() {   // coordenadas locais do plano da tela
    p = esp_placa_tela;
    fundo = p + tela_esp + folga + 0.3;
    // trilhos laterais em L (a tela desliza de cima para baixo)
    for (s = [-1, 1]) mirror([s < 0 ? 1 : 0, 0, 0]) {
        translate([tela_pcb_d / 2 + folga, -9, -fundo - 1.2]) cube([1.6, 18, fundo + 1.2 - p + 0.01]);
        translate([tela_pcb_d / 2 - 1.6, -9, -fundo - 1.2]) cube([1.6 + folga + 1.6, 18, 1.2]);
    }
    // batente embaixo da aba, com cunha por baixo (imprime sem suporte com a tela inclinada)
    yb = -tela_pcb_d / 2 - tela_aba_y - folga;
    hull() {
        translate([-tela_aba_x / 2 - 2, yb - 2, -fundo]) cube([tela_aba_x + 4, 2, fundo - p + 0.01]);
        translate([-tela_aba_x / 2 - 2, yb - 2 - 2.2 * (fundo - p), -p - 0.01]) cube([tela_aba_x + 4, 0.01, 0.01]);
    }
}

// ======================================================================= TAMPA
// Topo achatado: é ali que se toca. O sensor fica colado por dentro.
// Imprime em pé, com a borda na mesa. Presa por 3 ímãs.
module tampa() {
    teto = z_topo - pele_toque;
    difference() {
        intersection() { seixo(); faixa(z_coroa, z_topo); }
        // bolso do sensor: deixa só a "pele" de plástico em cima (o toque passa por ela)
        translate([0, 0, z_coroa - 1]) linear_extrude(teto - z_coroa + 1)
            offset(r = 1) square([toque_x + 2 * folga - 2, toque_y + 2 * folga - 2], center = true);
        // ímãs
        for (a = [90, 210, 330]) rotate([0, 0, a]) translate([raio_ima(), 0, z_coroa - 0.01]) cylinder(d = ima_d, h = ima_h + 0.01);
    }
}

altura_espacador = (z_borda - (z_deck + deck_esp)) + piso_cab + 0.4;

// ================================================================== MONTAGEM
module servo_fantasma() {
    translate([-sv_corpo_x / 2, sv_centro_y - sv_corpo_y / 2, z_servo_base]) cube([sv_corpo_x, sv_corpo_y, sv_corpo_z]);
    translate([-sv_corpo_x / 2, sv_centro_y - 32.3 / 2, z_servo_base + sv_aba_topo - 2.5]) cube([sv_corpo_x, 32.3, 2.5]);
    translate([0, 0, z_deck]) cylinder(d = sv_cupula_d, h = 4);
    translate([0, sv_lobo_dist, z_deck]) cylinder(d = sv_lobo_d, h = 4);
    translate([0, 0, z_deck + 4]) cylinder(d = 4.8, h = 3.2);
}
module braco_fantasma() {   // braço reto apoiado no eixo
    translate([0, 0, z_deck + 4.4]) cylinder(d = 7, h = 3.6);
    translate([0, 0, z_deck + 6.2]) hull() { for (s = [-1, 1]) translate([0, s * 16, 0]) cylinder(d = 4, h = 1.8); cylinder(d = 6.6, h = 1.8); }
}
module placa_fantasma() translate([-placa_x / 2, -placa_y / 2, piso + placa_altura]) cube([placa_x, placa_y, 1.6]);
module chave_fantasma() na_traseira(ang_chave, 1.6) {   // borda por fora, corpo e terminais por dentro
    cylinder(d = chave_aba_d, h = 2.5);
    translate([0, 0, -15]) cylinder(d = 16, h = 15);
    translate([-4, -1, -22]) cube([8, 2, 7]);
}

module montagem() {
    color("white") corpo();
    color("gainsboro") deck();
    color("royalblue") servo_fantasma();
    color("ivory") braco_fantasma();
    color("green", 0.8) placa_fantasma();
    color("white") cabeca();
    color("black") no_plano_tela() modulo_tela();
    color("whitesmoke") tampa();
    color("black") chave_fantasma();
}

// Peças na posição de imprimir
if (parte == "montagem") montagem();
else if (parte == "corpo") corpo();
else if (parte == "deck") translate([0, 0, z_deck + deck_esp]) rotate([180, 0, 0]) deck();
else if (parte == "cabeca") translate([0, 0, -z_borda]) cabeca();
else if (parte == "tampa") translate([0, 0, -z_coroa]) tampa();
else if (parte == "espacadores") for (i = [0, 1]) translate([i * 10, 0, 0]) difference() {
    cylinder(d = espacador_d, h = altura_espacador); translate([0, 0, -1]) cylinder(d = 3.4, h = 20); }
// peças na posição da montagem (para conferências e imagens)
else if (parte == "m_corpo") corpo();
else if (parte == "m_deck") deck();
else if (parte == "m_cabeca") cabeca();
else if (parte == "m_tampa") tampa();
else if (parte == "m_servo") servo_fantasma();
else if (parte == "m_braco") braco_fantasma();
else if (parte == "m_placa") placa_fantasma();
else if (parte == "m_tela") no_plano_tela() modulo_tela();
else if (parte == "m_chave") chave_fantasma();
