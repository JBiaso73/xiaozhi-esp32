// Cenas para as imagens da v3 (usa os STL já gerados em ../stl)
include <../sophia_seixo.scad>
parte = "nada";
vista = "frente";   // frente, tras, explodida, corte
marca = -1;

cor_seixo = [0.70, 0.76, 0.86];    // prata-azulado (seda)
cor_tampa = [0.80, 0.84, 0.91];
cor_deck = [0.55, 0.58, 0.63];

module tela_acesa() no_plano_tela() {
    color([0.05, 0.05, 0.07]) translate([0, 0, -esp_placa_tela - 0.2]) cylinder(d = tela_janela_d, h = 0.2);
    // carinha da Sophia
    color([0.45, 0.75, 1.0]) translate([0, 0, -esp_placa_tela - 0.1]) {
        for (s = [-1, 1]) translate([s * 6.5, 3, 0]) scale([1, 1.5, 1]) cylinder(d = 4.2, h = 0.3, $fn = 32);
        translate([0, -6, 0]) difference() {
            cylinder(r = 6, h = 0.3, $fn = 48);
            translate([0, 0, -1]) cylinder(r = 4.6, h = 2, $fn = 48);
            translate([-10, 0, -1]) cube([20, 10, 2]);
        }
    }
}

module st(n) import(str("../stl/m_", n, ".stl"));

module cena_montada(corte = false) {
    if (!corte) {
        color(cor_seixo) st("corpo");
        color(cor_seixo) st("cabeca");
        color(cor_tampa) st("tampa");
        tela_acesa(); color([0.08, 0.08, 0.08]) st("chave");
    } else {
        color(cor_seixo) st("c_corpo");
        color(cor_seixo) st("c_cabeca");
        color(cor_tampa) st("c_tampa");
        color(cor_deck) st("c_deck");
        color([0.20, 0.36, 0.80]) st("servo");
        color("ivory") st("braco");
        color([0.1, 0.5, 0.25]) st("placa");
        color([0.1, 0.1, 0.1]) st("tela");
        // alto-falante, microfone, sensor de toque, espaçadores
        color([0.25, 0.25, 0.28]) translate([0, 0, piso]) cylinder(d = af_d, h = 14);
        color([0.1, 0.45, 0.3]) rotate([0, 0, -90]) translate([raio(z_mic) - parede - 1.5, 0, z_mic]) rotate([0, -90, 0]) cylinder(d = mic_placa_d, h = 1.6);
        color([0.75, 0.15, 0.15]) translate([-toque_x / 2, -toque_y / 2, z_topo - pele_toque - 1.6]) cube([toque_x, toque_y, 1.6]);
        for (s = [-1, 1]) color("white") rotate([0, 0, s * ret_ang]) translate([ret_r, 0, z_deck + deck_esp])
            difference() { cylinder(d = espacador_d, h = altura_espacador); translate([0, 0, -1]) cylinder(d = 3.4, h = 20); }
    }
}

dz = [0, 20, 45, 80, 115];   // explodida: corpo, deck, espaçadores, cabeça, tampa
module cena_explodida() {
    color(cor_seixo) st("corpo");
    color([0.1, 0.5, 0.25]) st("placa");
    color([0.20, 0.36, 0.80]) translate([0, 0, dz[1]]) st("servo");
    color("ivory") translate([0, 0, dz[1]]) st("braco");
    color(cor_deck) translate([0, 0, dz[1]]) st("deck");
    for (s = [-1, 1]) color("white") rotate([0, 0, s * ret_ang]) translate([ret_r, 0, z_deck + deck_esp + dz[2]])
        difference() { cylinder(d = espacador_d, h = altura_espacador); translate([0, 0, -1]) cylinder(d = 3.4, h = 20); }
    color(cor_seixo) translate([0, 0, dz[3]]) st("cabeca");
    color([0.1, 0.1, 0.1]) translate([0, 0, dz[3]]) st("tela");
    color(cor_tampa) translate([0, 0, dz[4]]) st("tampa");
    color([0.08, 0.08, 0.08]) st("chave");
}

// pontos para as legendas
pts_explodida = [
    [-35, -30, 30],                                    // 0 corpo
    [0, 0, z_deck + dz[1] + 3],                        // 1 deck + servo
    [ret_r * cos(ret_ang), ret_r * sin(ret_ang), z_deck + deck_esp + dz[2] + 4],   // 2 espaçadores
    [-40, -30, 90 + dz[3]],                            // 3 cabeça
    [0, -46, z_tela + dz[3] - 10],                     // 4 tela
    [0, -20, z_topo + dz[4] - 2],                      // 5 tampa
    [-12, 0, z_borda + dz[3] + 1],                     // 6 janela dos fios
    [-34, 34, 20],                                     // 7 placa
];
pts_tras = [
    [raio(z_traseira) * cos(ang_chave), raio(z_traseira) * sin(ang_chave), z_traseira],
    [raio(z_traseira) * cos(ang_usb), raio(z_traseira) * sin(ang_usb), z_traseira],
    [0, raio(z_borda), z_borda],
    [0, raio(z_coroa) - 1, z_coroa + 0.5],
];
pts_corte = [
    [0, raio(z_borda) - 1, z_borda],            // 0 cabeça apoiada na borda
    [0, 0, z_deck + 1.5],                       // 1 deck
    [0, 10, z_deck - 12],                       // 2 servo
    [0, 12, z_deck + 7.5],                      // 3 braço no piso
    [0, -30, z_tela],                           // 4 tela
    [0, 0, z_topo - 1],                         // 5 sensor de toque
    [0, 30, 20],                                // 6 placa
    [0, 0, 8],                                  // 7 alto-falante
    [0, -raio(z_mic) + 1, z_mic],               // 8 microfone
];
module marcador(p) color("red") translate(p) sphere(d = 2.4, $fn = 16);

if (marca >= 0) marcador((vista == "explodida" ? pts_explodida : vista == "tras" ? pts_tras : pts_corte)[marca]);
else if (vista == "frente" || vista == "tras") cena_montada();
else if (vista == "explodida") cena_explodida();
else if (vista == "corte") cena_montada(true);
