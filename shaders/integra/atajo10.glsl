// atajo10.glsl - el atajo del resolve (shaders/prototipo/atajo.glsl) para imagenes de 10 bits. SPDX-License-Identifier: GPL-3.0-or-later
//
// No es de FGNG. El de 8 bits aparta la interfaz del juego por su marca, que va en el alfa. Con 10 bits el alfa son dos bits y el juego los
// deja siempre puestos (motion/hdr.glsl): esa marca diria "interfaz" en toda la pantalla y el atajo no se tomaria nunca. Aqui la interfaz se
// aparta como hacen las propias reglas de FGNG con 10 bits: por su sitio. Va por el camino entero:
//   - lo que B no enseña (un hueco) y lo que cae fuera de la pantalla;
//   - el minimapa con todo su borde (110 pixeles, hasta donde miran hdr_hold y hdr_panel), en el sitio y en las dos muestras;
//   - la caja de cada elemento que este a la vista (dinero, barras, telefono...), igual;
//   - la brujula, si la regla de su caja esta puesta (hud_fix 16), y todo si se usan las mascaras exactas de la interfaz;
//   - algo quieto encima de un mundo que se mueve.
// El umbral es el mismo numero sobre los codigos de 10 bits llevados a 0..255, como hace FGNG con los suyos (motion/hold.glsl).
#ifndef ATAJO
#define ATAJO 16.0
#endif

bool atajo_en_interfaz(vec2 q, vec2 size, float k, bool grande, uint puestos, bool brujula)
{
    return on_minimap(q, 110.0, k, grande) || (brujula && in_compass(q, k)) || (puestos != 0u && hdr_in_up_box(q, size, puestos, grande));
}

bool atajo(ivec2 p, uint cell, float t, float s, vec2 size)
{
    if (keys.k[cell] == 0u || (ui.flags & UI_EXACT) != 0u)
        return false;
    const vec2 c = vec2(p) + 0.5, m = unpackHalf2x16(field.f[cell * 2u]) * s;
    const vec2 qA = c + t * m, qB = c - (1.0 - t) * m;
    if (any(lessThan(min(qA, qB), vec2(0.0))) || any(greaterThanEqual(max(qA, qB), size)))
        return false;
    if ((ui.flags & UI_HUD) != 0u) {
        const float k = size.y / 2160.0;
        const bool grande = ui_map_large(), brujula = hud_compass_box(ui.flags, ui_hud());
        const uint puestos = hdr_elements_up();
        if (atajo_en_interfaz(c, size, k, grande, puestos, brujula) || atajo_en_interfaz(qA, size, k, grande, puestos, brujula) ||
            atajo_en_interfaz(qB, size, k, grande, puestos, brujula))
            return false;
    }
    const vec4 cA = textureLod(older, sharp(qA) / size, 0.0) * 255.0, cB = textureLod(newer, sharp(qB) / size, 0.0) * 255.0;
    const vec4 a = px(older, p), b = px(newer, p);
    const bool encima = dot(m, m) > 4.0 && mx3(ad3(a, b)) < ATAJO && mx3(ad3(cA, a)) > ATAJO;
    if (encima || mx3(ad3(cA, cB)) > ATAJO)
        return false;
    imageStore(dst, p, (t < 0.5 ? cA : cB) / 255.0);
    return true;
}
