// atajo.glsl - el atajo del resolve: donde las dos muestras ya coinciden no hay nada que corregir. SPDX-License-Identifier: GPL-3.0-or-later
//
// No es de FGNG: es una prueba para abaratarlo, y solo entra en las variantes que prototipo/mac/metal.sh construye en el Mac.
// El resolve de FGNG decide en cada pixel cual de las dos muestras (A en qA, B en qB) vale, con reglas que leen decenas de sitios. Si las
// dos dan el mismo color, elija la que elija sale lo mismo. Se queda fuera, y va por el camino entero, todo lo que esas reglas protegen:
//   - lo que B no enseña (un hueco) y lo que cae fuera de la pantalla;
//   - la marca de la interfaz del juego (el alfa) en el sitio o en las muestras;
//   - algo quieto encima de un mundo que se mueve: el sitio es igual en los dos fotogramas y no es lo que trae el movimiento.
// Tiene que ir entero el grupo de 32 pixeles por el atajo para ahorrar: uno solo que no, y los 32 pagan el camino entero.
#ifndef ATAJO
#define ATAJO 8.0 // de 255: hasta cuanto pueden diferir las dos muestras
#endif

bool atajo(ivec2 p, uint cell, float t, float s, vec2 size)
{
    if (keys.k[cell] == 0u)
        return false;
    const vec2 c = vec2(p) + 0.5, m = unpackHalf2x16(field.f[cell * 2u]) * s;
    const vec2 qA = c + t * m, qB = c - (1.0 - t) * m;
    if (any(lessThan(min(qA, qB), vec2(0.0))) || any(greaterThanEqual(max(qA, qB), size)))
        return false;
    const vec4 cA = textureLod(older, sharp(qA) / size, 0.0) * 255.0, cB = textureLod(newer, sharp(qB) / size, 0.0) * 255.0;
    const vec4 a = px(older, p), b = px(newer, p);
    const bool marca = off_level(a.a) || off_level(b.a) || off_level(cA.a) || off_level(cB.a);
    const bool encima = dot(m, m) > 4.0 && mx3(ad3(a, b)) < ATAJO && mx3(ad3(cA, a)) > ATAJO;
    if (marca || encima || mx3(ad3(cA, cB)) > ATAJO)
        return false;
    imageStore(dst, p, (t < 0.5 ? cA : cB) / 255.0);
    return true;
}
