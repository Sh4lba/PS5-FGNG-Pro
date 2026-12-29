/* variantes.hpp - FGNG tal cual y las versiones mas baratas que se comparan (metal.mm). SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef VARIANTES_HPP
#define VARIANTES_HPP
#include <map>
#include "../../common/ng_switch.h"
#include <string>

struct Variante {
    const char *nombre;
    int divide; /* el campo de movimiento, a 1/divide del tamano al que dibuja el juego */
    int hold; /* hold_fix */
    std::map<std::string, std::string> otros; /* pasadas con otro programa */
    bool diez = false; /* imagenes de 10 bits, como las del juego: sin marca de interfaz en el alfa */
    unsigned interfaz = 0; /* mas ajustes del bloque de la interfaz: 8192, el mapa grande (tools/nucleo_integrado.py) */

    template <typename S> S campo(S s) const { return S{ s.w, s.h, s.rw / divide, s.rh / divide }; }
    std::string archivo(const std::string &pasada) const
    {
        const auto o = otros.find(pasada);
        return o == otros.end() ? pasada : o->second;
    }
};

inline const Variante *busca_variante(const std::string &n)
{
    static const Variante todas[] = {
        /* FGNG tal cual, y con sus propios ajustes de la regla de la sombra (docs/SWITCHES.md, hold_fix) */
        { "fgng", 1, NG_DEF_hold_fix, {} },
        { "fgng11", 1, 11, {} },
        { "fgng41", 1, 41, {} },
        { "fgng43", 1, 43, {} },
        { "apie", 1, NG_DEF_hold_fix, { { "resolve", "resolve_apie" } } },
        /* que regla cuesta y que regla estropea: solo para entenderlo, sin corregir huecos o sombras no vale para el juego */
        { "sinreglas", 1, NG_DEF_hold_fix, { { "resolve", "resolve_sinreglas" } } },
        { "sinrelleno", 1, NG_DEF_hold_fix, { { "resolve", "resolve_sinrelleno" } } },
        { "sinretener", 1, NG_DEF_hold_fix, { { "resolve", "resolve_sinretener" } } },
        { "suelo", 1, NG_DEF_hold_fix, { { "resolve", "resolve_suelo" } } }, /* cota: todo por el atajo, valga o no */
        { "mapa8", 1, NG_DEF_hold_fix, { { "resolve", "resolve_mapa8" } } }, /* blanco donde vale el atajo */
        { "mapa16", 1, NG_DEF_hold_fix, { { "resolve", "resolve_mapa16" } } },
        /* mas baratas */
        { "atajo4", 1, NG_DEF_hold_fix, { { "resolve", "resolve_atajo4" } } },
        { "atajo8", 1, NG_DEF_hold_fix, { { "resolve", "resolve_atajo8" } } },
        { "atajo16", 1, NG_DEF_hold_fix, { { "resolve", "resolve_atajo16" } } },
        { "atajo24", 1, NG_DEF_hold_fix, { { "resolve", "resolve_atajo24" } } },
        { "atajo250", 1, NG_DEF_hold_fix, { { "resolve", "resolve_atajo250" } } }, /* el atajo sin mirar si las dos muestras coinciden */
        { "campo2", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" } } },
        { "campo2atajo8", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve_atajo8" } } },
        { "campo2atajo16", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve_atajo16" } } },
        { "campo2atajo8h43", 2, 43, { { "snap", "snap_medio" }, { "resolve", "resolve_atajo8" } } },
        { "campo2atajo8pie", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve_apieatajo" } } },
        /* con imagenes de 10 bits: FGNG; lo que lleva el nucleo integrado; y el atajo del prototipo, que ahi no se toma nunca */
        { "diez", 1, NG_DEF_hold_fix, { { "resolve", "resolve10" } }, true },
        { "diezcampo2", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10" } }, true },
        { "integrado", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_resolve_atajo" }, { "hud0", "hud0_integra" }, { "hud1", "hud1_integra" } }, true, 8192 },
        { "mapaintegrado", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_mapa" }, { "hud0", "hud0_integra" }, { "hud1", "hud1_integra" } }, true, 8192 },
        /* lo que genero en el juego a las 21:08 del 29 de diciembre: sin saber cuando esta escondido el mapa (metal.sh, si esta esa copia) */
        { "sinmirarmapa", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_atajo_antes" }, { "hud0", "hud0_integra_antes" }, { "hud1", "hud1_integra_antes" } }, true, 8192 },
        /* solo una de sus dos correcciones de la interfaz, y ninguna: lo que genero en el juego el 29 de diciembre de 2026 y salia cortado */
        { "cortado", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_resolve_atajo" } }, true },
        { "solocajas", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_resolve_atajo" }, { "hud0", "hud0_integra" }, { "hud1", "hud1_integra" } }, true },
        { "integrado4", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_atajo4" } }, true },
        { "integrado8", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_atajo8" } }, true },
        { "integradoviejo", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_viejo" } }, true },
        { "mapadiez", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_mapa" } }, true },
        { "mapaviejo", 2, NG_DEF_hold_fix, { { "snap", "snap_medio" }, { "resolve", "resolve10_mapaviejo" } }, true },
    };
    for (const Variante &v : todas)
        if (n == v.nombre)
            return &v;
    return nullptr;
}
#endif
