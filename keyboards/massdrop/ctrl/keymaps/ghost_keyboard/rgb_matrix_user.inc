// !!! DO NOT ADD #pragma once !!! //

RGB_MATRIX_EFFECT(GHOST_REACTIVE)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

extern bool ghost_reactive_render(effect_params_t* params);

static bool GHOST_REACTIVE(effect_params_t* params) {
    return ghost_reactive_render(params);
}

#endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
