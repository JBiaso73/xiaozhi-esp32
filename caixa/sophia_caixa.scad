// =============================================================================
//  Caixa da Sophia — "cabeça sobre base" (JDB Teck)
//  ESP32-S3 em placa perfurada 5x7 cm, MAX98357A, alto-falante, INMP441,
//  tela redonda GC9A01 1,28" (módulo 38 x 45,5 mm), sensor de toque e servo SG90.
//
//  v2 (29/11/2026): abertura para o ressalto redondo que o SG90 tem ao lado da
//  engrenagem (eixo auxiliar), e fenda dos fios girada para 195 graus, com ±35 graus,
//  para sobrar parede entre ela e essa abertura. Base e pescoço mudaram juntos.
//
//  Como usar: abra no OpenSCAD, confira as MEDIDAS logo abaixo com um paquímetro,
//  escolha a peça em "parte" e exporte o STL (F6 e depois F7).
//  Todas as medidas em milímetros.
// =============================================================================

parte = "montagem";   // "montagem", "base", "fundo", "cabeca", "tampa_cabeca", "pescoco"

/* [Impressora] */
folga = 0.3;          // folga de encaixe (aumente se as peças ficarem justas)
$fn = 96;

/* [Base] */
base_d = 106;         // diâmetro da base
base_h = 64;          // altura da base
parede = 2.4;         // espessura das paredes da base
teto = 3;             // espessura do topo da base
chanfro_base = 4;     // chanfro da borda de cima (imprime sem suporte)
fundo_esp = 2.4;      // espessura da tampa de baixo

/* [Placa perfurada com o ESP32] */
placa_x = 70;         // comprimento da placa perfurada
placa_y = 50;         // largura
placa_furo_margem = 3;// distância do centro do furo até a borda
placa_altura = 16;    // altura dos pinos de apoio (espaço do alto-falante embaixo da placa)

/* [Alto-falante (som sai por baixo)] */
af_d = 40;            // diâmetro do alto-falante (recomendado 40 mm, 4 ohm 3 W)

/* [Microfone INMP441] */
mic_placa_d = 15;     // diâmetro da plaquinha do microfone
mic_dist = 40;        // distância do centro, na frente

/* [Servo SG90] */
sv_corpo_x = 12.4;    // largura do corpo
sv_corpo_y = 22.8;    // comprimento do corpo
sv_corpo_z = 22.7;    // altura do corpo (sem a engrenagem de cima)
sv_eixo = 5.9;        // do eixo até a ponta do corpo
sv_furos = 27.8;      // distância entre os furos das abas
sv_aba_topo = 18.4;   // da base do corpo até o topo das abas
sv_cupula_d = 12.4;   // engrenagem redonda em cima do corpo
sv_lobo_d = 8;        // ressalto redondo ao lado dela (eixo auxiliar), também em cima do corpo
sv_lobo_dist = 8.5;   // do eixo de saída até o centro desse ressalto, no sentido do corpo
                      // (meça o seu servo; a abertura já leva 0,5 mm de folga em volta)

/* [Cabeça] */
cab_x = 66;           // largura
cab_z = 62;           // altura
cab_y = 42;           // profundidade
cab_raio = 18;        // arredondamento dos cantos (vista de frente)
cab_parede = 2.2;
cab_chanfro = 3;      // chanfro da frente

/* [Tela GC9A01] */
tela_janela_d = 33.6; // área visível (32,4) + folga
tela_pcb_d = 38;      // parte redonda da plaquinha
tela_aba = 16;        // largura da abertura para a aba com os pinos (lado direito)

/* [Sensor de toque (por dentro do topo da cabeça)] */
toque_x = 27;         // tamanho do módulo de toque
toque_y = 27;
toque_pele = 1.0;     // plástico que fica por cima do sensor (o toque passa por ele)

/* [Gravação embaixo da base] */
gravacao = "SOPHIA  JDB TECK";
serie = "No 0000001-A";

/* [Pescoço] */
pesc_ext = 34;        // diâmetro externo do pescoço
pesc_int = 29;        // diâmetro interno (passagem dos fios)
pesc_h = 12;          // altura do tubo
disco_d = 52;         // disco que gira sobre a base (esconde o braço do servo)
disco_esp = 4;
flange_d = 44;        // aba que parafusa na cabeça
flange_esp = 3;
fio_r = 11.3;         // raio da passagem dos fios no disco e no topo da base
fio_d = 6;            // diâmetro do furo dos fios (feixe de ~10 fios finos)
giro_max = 35;        // quanto a cabeça pode virar para cada lado (fenda dos fios)
fenda_centro = 195;   // onde fica a fenda dos fios (180 = esquerda, olhando de frente)

// ------------------------------------------------------------------ derivados
base_r = base_d / 2;
base_ri = base_r - parede;
z_teto_baixo = base_h - teto;                 // face de baixo do topo
z_servo_base = z_teto_baixo - sv_corpo_z;     // fundo do corpo do servo
sv_centro_y = (sv_corpo_y / 2) - sv_eixo;     // centro do corpo, com o eixo na origem
boss_r = base_ri - 3.6;                       // parafusos da tampa de baixo
boss_ang = [30, 150, 270];
placa_furos = [for (sx = [-1, 1], sy = [-1, 1])
    [sx * (placa_x / 2 - placa_furo_margem), sy * (placa_y / 2 - placa_furo_margem)]];

// ======================================================================= BASE
module perfil_base() {
    polygon([[0, 0], [base_r, 0], [base_r, base_h - chanfro_base],
             [base_r - chanfro_base, base_h], [0, base_h]]);
}

module base() {
    difference() {
        union() {
            difference() {
                rotate_extrude() perfil_base();
                // oco por dentro (aberto embaixo)
                translate([0, 0, -1]) cylinder(r = base_ri, h = z_teto_baixo + 1);
            }
            // torres dos parafusos da tampa de baixo (com rampa: imprime de cabeça para baixo)
            for (a = boss_ang) rotate([0, 0, a]) translate([boss_r, 0, 0])
                hull() {
                    translate([0, 0, fundo_esp]) cylinder(d = 8, h = 10);
                    translate([3, 0, fundo_esp]) cylinder(d = 3, h = 18);
                }
            // pinos do servo (descem do teto até as abas)
            for (s = [-1, 1]) translate([0, sv_centro_y + s * sv_furos / 2, z_servo_base + sv_aba_topo])
                cylinder(d = 4.8, h = z_teto_baixo - (z_servo_base + sv_aba_topo) + 0.01);
            // bercinho do microfone
            translate([0, -mic_dist, z_teto_baixo - 2])
                difference() {
                    cylinder(d = mic_placa_d + 3.2, h = 2.01);
                    translate([0, 0, -1]) cylinder(d = mic_placa_d + folga * 2, h = 4);
                }
        }
        // furos dos parafusos da tampa de baixo (M3 autoatarraxante)
        for (a = boss_ang) rotate([0, 0, a]) translate([boss_r, 0, -1]) cylinder(d = 2.6, h = 12);
        // furos dos parafusos do servo (os que vêm com ele)
        for (s = [-1, 1]) translate([0, sv_centro_y + s * sv_furos / 2, z_servo_base + sv_aba_topo - 1])
            cylinder(d = 1.8, h = 6);
        // engrenagem do servo e o ressalto ao lado dela atravessam o teto
        translate([0, 0, z_teto_baixo - 1]) hull() {
            cylinder(d = sv_cupula_d + 1, h = teto + 2);
            translate([0, sv_lobo_dist, 0]) cylinder(d = sv_lobo_d + 1, h = teto + 2);
        }
        // fenda dos fios da cabeça (arco do lado esquerdo)
        translate([0, 0, z_teto_baixo - 1]) fenda_fios(teto + 2);
        // furinho do microfone
        translate([0, -mic_dist, z_teto_baixo - 1]) cylinder(d = 2.5, h = teto + 2);
        // saída do cabo USB (atrás, embaixo)
        translate([0, base_r, 0]) cube([12, 3 * parede + 2, 2 * (fundo_esp + 7)], center = true);
    }
}

module fenda_fios(h) {
    largura = fio_d;
    for (a = [fenda_centro - giro_max : 2 : fenda_centro + giro_max - 2])
        hull() {
            rotate([0, 0, a]) translate([fio_r, 0, 0]) cylinder(d = largura, h = h, $fn = 24);
            rotate([0, 0, a + 2]) translate([fio_r, 0, 0]) cylinder(d = largura, h = h, $fn = 24);
        }
}

// ============================================================ TAMPA DE BAIXO
module fundo() {
    d = 2 * base_ri - 2 * folga;
    difference() {
        union() {
            cylinder(d = d, h = fundo_esp);
            // apoios da placa perfurada
            for (p = placa_furos) translate([p[0], p[1], 0]) cylinder(d = 6, h = fundo_esp + placa_altura);
            // anel que centraliza o alto-falante (cole com cola quente)
            difference() {
                cylinder(d = af_d + folga * 2 + 3.2, h = fundo_esp + 3);
                translate([0, 0, -1]) cylinder(d = af_d + folga * 2, h = 10);
            }
        }
        // grade do som
        for (x = [-20 : 4.2 : 20], y = [-20 : 3.64 : 20]) {
            dx = (round(y / 3.64) % 2 == 0) ? 0 : 2.1;
            if (norm([x + dx, y]) < af_d / 2 - 4) translate([x + dx, y, -1]) cylinder(d = 2.6, h = fundo_esp + 2, $fn = 6);
        }
        // parafusos para a placa (M2 / M2,5)
        for (p = placa_furos) translate([p[0], p[1], fundo_esp]) cylinder(d = 2.0, h = placa_altura + 1);
        // parafusos da tampa (cabeça escareada por baixo)
        for (a = boss_ang) rotate([0, 0, a]) translate([boss_r, 0, -1]) {
            cylinder(d = 3.4, h = fundo_esp + 2);
            cylinder(d1 = 6.5, d2 = 3.4, h = 1.6 + 1);
        }
        // gravação por baixo (espelhada, para ler olhando a base virada)
        translate([0, -30, -0.01]) mirror([1, 0, 0]) linear_extrude(0.6)
            text(gravacao, size = 5, halign = "center", valign = "center", font = "Liberation Sans:style=Bold");
        translate([0, -38, -0.01]) mirror([1, 0, 0]) linear_extrude(0.6)
            text(serie, size = 3.6, halign = "center", valign = "center", font = "Liberation Sans");
        // rebaixos para pezinhos de borracha adesivos (10 mm)
        for (a = [45 : 90 : 315]) rotate([0, 0, a]) translate([base_ri - 9, 0, -0.01]) cylinder(d = 10.6, h = 0.8);
    }
}

// ===================================================================== CABEÇA
module rr(x, z, r, h) {   // retângulo arredondado no plano X-Z, extrudado em Y
    rotate([-90, 0, 0]) linear_extrude(h)
        offset(r = r) square([x - 2 * r, z - 2 * r], center = true);
}

module casca_cabeca() {
    hull() {
        translate([0, -cab_y / 2, 0]) rr(cab_x - 2 * cab_chanfro, cab_z - 2 * cab_chanfro, cab_raio - cab_chanfro, 0.01);
        translate([0, -cab_y / 2 + cab_chanfro, 0]) rr(cab_x, cab_z, cab_raio, cab_y - cab_chanfro);
    }
}

boss_cab_x = cab_x / 2 - cab_parede - 3;
boss_cab_z = -18;     // torres embaixo, longe da aba de pinos da tela

module cabeca() {
    ri = cab_raio - cab_parede;
    difference() {
        union() {
            difference() {
                casca_cabeca();
                // oco (aberto atrás)
                translate([0, -cab_y / 2 + cab_parede, 0]) rr(cab_x - 2 * cab_parede, cab_z - 2 * cab_parede, ri, cab_y);
            }
            // berço da tela (anel por dentro da frente, aberto do lado dos pinos)
            translate([0, -cab_y / 2 + cab_parede, 0]) rotate([-90, 0, 0])
                difference() {
                    cylinder(d = tela_pcb_d + 2 * folga + 3.2, h = 5);
                    translate([0, 0, -1]) cylinder(d = tela_pcb_d + 2 * folga, h = 7);
                    translate([10, -tela_aba / 2, -1]) cube([30, tela_aba, 7]);
                }
            // torres dos parafusos da tampa de trás
            for (s = [-1, 1]) translate([s * boss_cab_x, -cab_y / 2 + cab_parede, boss_cab_z]) rotate([-90, 0, 0])
                cylinder(d = 6, h = cab_y - cab_parede - 2);
        }
        // janela da tela
        translate([0, -cab_y / 2 - 1, 0]) rotate([-90, 0, 0]) cylinder(d = tela_janela_d, h = cab_parede + 2);
        // rebaixo atrás para a tampa
        translate([0, cab_y / 2 - 2, 0]) rr(cab_x - 2 * cab_parede + 2, cab_z - 2 * cab_parede + 2, cab_raio - cab_parede + 1, 3);
        // furos das torres (M2,5 autoatarraxante)
        for (s = [-1, 1]) translate([s * boss_cab_x, cab_y / 2 - 12, boss_cab_z]) rotate([-90, 0, 0]) cylinder(d = 2.2, h = 13);
        // bolso do sensor de toque, por dentro do topo (deixa só uma "pele" de plástico)
        translate([0, 0, cab_z / 2 - cab_parede / 2 - 0.01 - toque_pele / 2])
            cube([toque_x + 2 * folga, toque_y + 2 * folga, cab_parede - toque_pele], center = true);
        // embaixo: passagem dos fios e parafusos do pescoço
        translate([0, 0, -cab_z / 2 - 1]) cylinder(d = pesc_int - 3, h = cab_parede + 2);
        for (a = [90, 210, 330]) rotate([0, 0, a]) translate([18, 0, -cab_z / 2 - 1]) cylinder(d = 2.9, h = cab_parede + 2);
    }
}

module tampa_cabeca() {
    x = cab_x - 2 * cab_parede + 2 - 2 * folga;
    z = cab_z - 2 * cab_parede + 2 - 2 * folga;
    difference() {
        rr(x, z, cab_raio - cab_parede + 1 - folga, 2);
        for (s = [-1, 1]) translate([s * boss_cab_x, -1, boss_cab_z]) rotate([-90, 0, 0]) {
            cylinder(d = 2.8, h = 4);
            translate([0, 0, 1.8]) cylinder(d1 = 2.8, d2 = 5.5, h = 1.5);
        }
        // respiro discreto (o calor da tela)
        for (i = [-2 : 2]) translate([i * 6, -1, -z / 2 + 8]) rotate([-90, 0, 0]) cylinder(d = 2.5, h = 4);
    }
}

// ==================================================================== PESCOÇO
module pescoco() {
    difference() {
        union() {
            cylinder(d = disco_d, h = disco_esp);
            cylinder(d = pesc_ext, h = disco_esp + pesc_h);
            // transição a 45° até a aba de cima (imprime sem suporte)
            translate([0, 0, disco_esp + pesc_h - (flange_d - pesc_ext) / 2])
                cylinder(d1 = pesc_ext, d2 = flange_d, h = (flange_d - pesc_ext) / 2);
            translate([0, 0, disco_esp + pesc_h]) cylinder(d = flange_d, h = flange_esp);
        }
        // oco
        translate([0, 0, disco_esp]) cylinder(d = pesc_int, h = 100);
        // encaixe do braço do servo (braço reto do SG90) por baixo do disco
        translate([0, 0, -0.01]) {
            translate([-3.4, -18.5, 0]) cube([6.8, 37, 2]);
            cylinder(d = 8, h = 2);
        }
        // parafuso central do braço e parafusinhos de fixação
        translate([0, 0, -1]) cylinder(d = 5.2, h = disco_esp + 2);
        for (s = [-1, 1]) translate([0, s * 10, -1]) cylinder(d = 1.6, h = disco_esp + 2);
        // passagem dos fios
        rotate([0, 0, fenda_centro]) translate([fio_r, 0, -1]) cylinder(d = fio_d, h = disco_esp + 2);
        // furos dos parafusos que prendem a cabeça
        for (a = [90, 210, 330]) rotate([0, 0, a]) translate([18, 0, disco_esp + pesc_h + flange_esp - 8])
            cylinder(d = 2.2, h = 9);
    }
}

// ============================================================== MONTAGEM
module servo_fantasma() {
    color("royalblue", 0.6) {
        translate([-sv_corpo_x / 2, sv_centro_y - sv_corpo_y / 2, z_servo_base]) cube([sv_corpo_x, sv_corpo_y, sv_corpo_z]);
        translate([-sv_corpo_x / 2, sv_centro_y - 32.3 / 2, z_servo_base + sv_aba_topo - 2.5]) cube([sv_corpo_x, 32.3, 2.5]);
        translate([0, 0, z_teto_baixo]) cylinder(d = sv_cupula_d, h = 4);
        translate([0, sv_lobo_dist, z_teto_baixo]) cylinder(d = sv_lobo_d, h = 4);
    }
}

module montagem() {
    z_disco = base_h + 3;
    color("white") base();
    color("lightgray") fundo();
    servo_fantasma();
    color("green", 0.7) translate([-placa_x / 2, -placa_y / 2, fundo_esp + placa_altura]) cube([placa_x, placa_y, 1.6]);
    color("dimgray") translate([0, 0, z_disco]) pescoco();
    z_cab = z_disco + disco_esp + pesc_h + flange_esp + cab_z / 2;
    color("white") translate([0, 0, z_cab]) cabeca();
    color("black") translate([0, -cab_y / 2 + 0.5, z_cab]) rotate([-90, 0, 0]) cylinder(d = 32.4, h = 0.6);
    color("whitesmoke") translate([0, cab_y / 2 - 2 + folga, z_cab]) tampa_cabeca();
}

z_disco_m = base_h + 3;
z_cab_m = z_disco_m + disco_esp + pesc_h + flange_esp + cab_z / 2;

// Peças já na posição de imprimir (lado plano na mesa).
if (parte == "montagem") montagem();
else if (parte == "base") translate([0, 0, base_h]) rotate([180, 0, 0]) base();   // de cabeça para baixo
else if (parte == "fundo") fundo();
else if (parte == "cabeca") translate([0, 0, cab_y / 2]) rotate([90, 0, 0]) cabeca();  // frente na mesa
else if (parte == "tampa_cabeca") rotate([90, 0, 0]) tampa_cabeca();
else if (parte == "pescoco") pescoco();
// (para as imagens) montagem em corte e peças lado a lado
else if (parte == "corte") difference() {
    montagem();
    translate([0, -200, -50]) cube([200, 200, 400]);
}
else if (parte == "pecas") {
    color("white") translate([-120, 0, base_h]) rotate([180, 0, 0]) base();
    color("lightgray") translate([0, 0, 0]) fundo();
    color("white") translate([100, 0, cab_y / 2]) rotate([90, 0, 0]) cabeca();
    color("whitesmoke") translate([185, 0, 0]) rotate([90, 0, 0]) tampa_cabeca();
    color("dimgray") translate([0, 85, 0]) pescoco();
}
// (para as imagens) peças na posição da montagem
else if (parte == "m_base") base();
else if (parte == "m_fundo") fundo();
else if (parte == "m_pescoco") translate([0, 0, z_disco_m]) pescoco();
else if (parte == "m_cabeca") translate([0, 0, z_cab_m]) cabeca();
else if (parte == "m_tampa") translate([0, cab_y / 2 - 2 + folga, z_cab_m]) tampa_cabeca();
else if (parte == "m_servo") servo_fantasma();
else if (parte == "m_placa") translate([-placa_x / 2, -placa_y / 2, fundo_esp + placa_altura]) cube([placa_x, placa_y, 1.6]);
else if (parte == "m_tela") translate([0, -cab_y / 2 + cab_parede, z_cab_m]) rotate([-90, 0, 0]) union() {
    cylinder(d = tela_pcb_d, h = 4.5); translate([0, -7, 0]) cube([26.5, 14, 4.5]); }
