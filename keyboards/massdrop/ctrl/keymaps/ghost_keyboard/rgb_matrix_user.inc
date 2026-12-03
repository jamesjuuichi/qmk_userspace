// !!! DO NOT ADD #pragma once !!! //

RGB_MATRIX_EFFECT(DELAYED_SOLID_REACTIVE)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

extern bool delayed_reactive_render(effect_params_t* params);

static bool DELAYED_SOLID_REACTIVE(effect_params_t* params) {
    return delayed_reactive_render(params);
}

#endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
