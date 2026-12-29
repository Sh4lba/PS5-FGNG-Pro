/* shader.S - el programa de la carga, dentro de la pieza. SPDX-License-Identifier: GPL-3.0-or-later */
    .section .rodata.car_shader, "a"
    .balign 16
    .globl car_shader
    .hidden car_shader
car_shader:
    .incbin CAR_SHADER
    .globl car_shader_fin
    .hidden car_shader_fin
car_shader_fin:
    .section .note.GNU-stack, "", %progbits
