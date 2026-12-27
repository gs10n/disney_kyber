#include <furi.h>
#include <gui/gui.h>
#include <gui/elements.h>
#include <gui/view_dispatcher.h>
#include <stdio.h>
#include "kyber.h"

enum {
    KyberView = 0,
    KyberRescan = 1,
    KyberStop = 2,
};

typedef struct {
    View* view;
    FuriThread* worker;
} KyberApp;

typedef struct {
    bool ready;
    uint32_t word;
} KyberModel;

static int32_t kyber_scan(void* context) {
    KyberApp* app = context;
    EM4305RxCapture* rx = malloc(sizeof(EM4305RxCapture));
    while(!(furi_thread_flags_get() & KyberStop)) {
        em4305_read_capture(9, rx);
        if(furi_thread_flags_get() & KyberStop) break;

        uint32_t word;
        if(!kyber_decode(rx, &word)) continue;
        with_view_model(
            app->view,
            KyberModel * model,
            {
                model->word = word;
                model->ready = true;
            },
            true);

        uint32_t flags =
            furi_thread_flags_wait(KyberRescan | KyberStop, FuriFlagWaitAny, FuriWaitForever);
        if(flags & KyberStop) break;
    }
    free(rx);
    return 0;
}

static void kyber_draw(Canvas* canvas, void* context) {
    const KyberModel* model = context;
    canvas_clear(canvas);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 64, 7, AlignCenter, AlignCenter, "Disney Kyber");
    canvas_set_font(canvas, FontPrimary);
    const char* title = model->ready ? kyber_name(model->word) : "Scanning...";
    canvas_draw_str_aligned(canvas, 64, 24, AlignCenter, AlignCenter, title);
    canvas_set_font(canvas, FontSecondary);
    if(model->ready) {
        char line[24];
        snprintf(line, sizeof(line), "Word 9: %08lX", (unsigned long)model->word);
        canvas_draw_str_aligned(canvas, 64, 39, AlignCenter, AlignCenter, line);
        elements_button_center(canvas, "Rescan");
    } else {
        canvas_draw_str_aligned(
            canvas, 64, 39, AlignCenter, AlignCenter, "Hold crystal against back");
        canvas_draw_str_aligned(canvas, 64, 56, AlignCenter, AlignCenter, "Back to cancel");
    }
}

static bool kyber_input(InputEvent* event, void* context) {
    KyberApp* app = context;
    if(event->type != InputTypeShort || event->key != InputKeyOk) return false;
    bool rescan = false;
    with_view_model(
        app->view,
        KyberModel * model,
        {
            rescan = model->ready;
            model->ready = false;
        },
        rescan);
    if(rescan) furi_thread_flags_set(furi_thread_get_id(app->worker), KyberRescan);
    return true;
}

static uint32_t kyber_back(void* context) {
    KyberApp* app = context;
    furi_thread_flags_set(furi_thread_get_id(app->worker), KyberStop);
    return VIEW_NONE;
}

int32_t disney_kyber_app(void* context) {
    UNUSED(context);
    Gui* gui = furi_record_open(RECORD_GUI);
    ViewDispatcher* dispatcher = view_dispatcher_alloc();
    KyberApp app = {.view = view_alloc()};
    app.worker = furi_thread_alloc_ex("KyberScan", 2048, kyber_scan, &app);
    view_allocate_model(app.view, ViewModelTypeLocking, sizeof(KyberModel));
    view_set_context(app.view, &app);
    view_set_draw_callback(app.view, kyber_draw);
    view_set_input_callback(app.view, kyber_input);
    view_set_previous_callback(app.view, kyber_back);
    view_dispatcher_add_view(dispatcher, KyberView, app.view);
    view_dispatcher_attach_to_gui(dispatcher, gui, ViewDispatcherTypeFullscreen);
    view_dispatcher_switch_to_view(dispatcher, KyberView);
    furi_thread_start(app.worker);
    view_dispatcher_run(dispatcher);

    // The firmware finishes any in-flight capture before releasing the RFID hardware.
    furi_thread_join(app.worker);
    furi_thread_free(app.worker);
    view_dispatcher_remove_view(dispatcher, KyberView);
    view_free(app.view);
    view_dispatcher_free(dispatcher);
    furi_record_close(RECORD_GUI);
    return 0;
}
