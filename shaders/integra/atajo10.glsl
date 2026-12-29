// atajo10.glsl - el atajo del resolve (shaders/prototipo/atajo.glsl) para imagenes de 10 bits. SPDX-License-Identifier: GPL-3.0-or-later
//
// No es de FGNG. El de 8 bits aparta la interfaz del juego por su marca, que va en el alfa. Con 10 bits el alfa son dos bits y el juego los
// deja siempre puestos (motion/hdr.glsl): esa marca diria "interfaz" en toda la pantalla y el atajo no se tomaria nunca. Aqui la interfaz se
// aparta como hacen las propias reglas de FGNG con 10 bits: por su sitio. Va por el camino entero:
//   - lo que B no enseña (un hueco) y lo que cae fuera de la pantalla;
//   - el minimapa con todo su borde (110 pixeles, hasta donde miran hdr_hold y hdr_panel), en el sitio y en las dos muestras. Si el juego lo ha escondido, no
//     (mapa_escondido, tools/nucleo_integrado.py);
//   - la caja de cada elemento que este a la vista (dinero, barras, telefono...), igual;
//   - la brujula, si la regla de su caja esta puesta (hud_fix 16), y todo si se usan las mascaras exactas de la interfaz;
//   - algo quieto encima de un mundo que se mueve.
// El umbral es el mismo numero sobre los codigos de 10 bits llevados a 0..255, como hace FGNG con los suyos (motion/hold.glsl).
#ifndef ATAJO
#define ATAJO 16.0
#endif

// lo..hi: la caja que encierra el sitio y sus dos muestras, en posiciones de una imagen de 3840 x 2160. Primero la caja, que son cuatro
// comparaciones; el estado de cada elemento solo se lee donde la caja lo toca. El mapa y el aviso del vehiculo cambian de sitio con el mapa
// grande: se apartan los dos sitios. (Mirar los tres puntos por separado, cada uno con todas las reglas, costaba lo que ahorra el atajo.)
bool atajo_toca(vec2 lo, vec2 hi, vec2 desde, vec2 hasta) { return all(lessThan(lo, hasta)) && all(greaterThanEqual(hi, desde)); }

bool atajo_en_interfaz(vec2 lo, vec2 hi, bool brujula)
{
    const float borde = 30.5 + 110.0;
    const vec2 mapa0 = vec2(min(hud_map_side(0u, false), hud_map_side(0u, true)), min(hud_map_side(1u, false), hud_map_side(1u, true)));
    const vec2 mapa1 = vec2(max(hud_map_side(2u, false), hud_map_side(2u, true)), max(hud_map_side(3u, false), hud_map_side(3u, true)));
    bool en = (!mapa_escondido && atajo_toca(lo, hi, mapa0 - borde, mapa1 + borde)) || (brujula && atajo_toca(lo, hi, vec2(1320.0, 30.0), vec2(2520.0, 170.0)));
    if ((ui.flags & UI_BOXES) != 0u)
        for (uint e = 0u; e < HUD_ELEMENTS; e++) {
            const vec2 a = vec2(float(hud_box(e, 0u, false, false)), float(min(hud_box(e, 1u, false, false), hud_box(e, 1u, false, true))));
            const vec2 b = vec2(float(hud_box(e, 2u, false, false)), float(max(hud_box(e, 3u, false, false), hud_box(e, 3u, false, true))));
            if (atajo_toca(lo, hi, a, b))
                en = en || ui_element_up(e);
        }
    return en;
}

bool atajo(ivec2 p, uint cell, float t, float s, vec2 size)
{
    if (keys.k[cell] == 0u || (ui.flags & UI_EXACT) != 0u)
        return false;
    const vec2 c = vec2(p) + 0.5, m = unpackHalf2x16(field.f[cell * 2u]) * s;
    const vec2 qA = c + t * m, qB = c - (1.0 - t) * m;
    if (any(lessThan(min(qA, qB), vec2(0.0))) || any(greaterThanEqual(max(qA, qB), size)))
        return false;
    const float k = 2160.0 / size.y;
    if ((ui.flags & UI_HUD) != 0u && atajo_en_interfaz(min(c, min(qA, qB)) * k, max(c, max(qA, qB)) * k, hud_compass_box(ui.flags, ui_hud())))
        return false;
    const vec4 cA = textureLod(older, sharp(qA) / size, 0.0) * 255.0, cB = textureLod(newer, sharp(qB) / size, 0.0) * 255.0;
    const vec4 a = px(older, p), b = px(newer, p);
    const bool encima = dot(m, m) > 4.0 && mx3(ad3(a, b)) < ATAJO && mx3(ad3(cA, a)) > ATAJO;
    if (encima || mx3(ad3(cA, cB)) > ATAJO)
        return false;
    imageStore(dst, p, (t < 0.5 ? cA : cB) / 255.0);
    return true;
}
