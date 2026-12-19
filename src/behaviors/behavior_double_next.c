#define DT_DRV_COMPAT zmk_behavior_double_next

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/hid.h>
#include <zmk/keys.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

struct behavior_double_next_config {
    int32_t timeout_ms;
};

static bool armed;
static struct k_work_delayable disarm_work;

static void disarm_work_handler(struct k_work *work) { armed = false; }

static void disarm(void) {
    armed = false;
    k_work_cancel_delayable(&disarm_work);
}

static int on_double_next_binding_pressed(struct zmk_behavior_binding *binding,
                                          struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct behavior_double_next_config *config = dev->config;

    if (armed) {
        disarm();
        return ZMK_BEHAVIOR_OPAQUE;
    }

    armed = true;
    k_work_reschedule(&disarm_work, K_MSEC(config->timeout_ms));
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_double_next_binding_released(struct zmk_behavior_binding *binding,
                                           struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_double_next_driver_api = {
    .binding_pressed = on_double_next_binding_pressed,
    .binding_released = on_double_next_binding_released,
};

static int double_next_keycode_state_changed_listener(const zmk_event_t *eh);

ZMK_LISTENER(behavior_double_next, double_next_keycode_state_changed_listener);
ZMK_SUBSCRIPTION(behavior_double_next, zmk_keycode_state_changed);

static int double_next_keycode_state_changed_listener(const zmk_event_t *eh) {
    struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);
    if (ev == NULL || !ev->state || !armed || is_mod(ev->usage_page, ev->keycode)) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    disarm();

    struct zmk_keycode_state_changed extra = *ev;
    bool already_down = zmk_hid_is_pressed(ZMK_HID_USAGE(ev->usage_page, ev->keycode));

    extra.timestamp = k_uptime_get();
    extra.state = !already_down;
    raise_zmk_keycode_state_changed(extra);
    extra.state = already_down;
    raise_zmk_keycode_state_changed(extra);

    return ZMK_EV_EVENT_BUBBLE;
}

static int behavior_double_next_init(const struct device *dev) {
    k_work_init_delayable(&disarm_work, disarm_work_handler);
    return 0;
}

#define DN_INST(n)                                                                                 \
    static const struct behavior_double_next_config behavior_double_next_config_##n = {           \
        .timeout_ms = DT_INST_PROP(n, timeout_ms),                                                 \
    };                                                                                             \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_double_next_init, NULL, NULL,                              \
                            &behavior_double_next_config_##n, POST_KERNEL,                         \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,                                   \
                            &behavior_double_next_driver_api);

DT_INST_FOREACH_STATUS_OKAY(DN_INST)

#endif
