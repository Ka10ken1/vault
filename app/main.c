#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/prctl.h>

#include "app/app.h"
#include "crypto/secret.h"
#include "ui/ui.h"

/* Stops the user's other programs from reading our memory, and crash dumps. */
static void protect_memory(void)
{
    prctl(PR_SET_DUMPABLE, 0);
}

static bool run(struct app *app)
{
    const struct ui_window_options options = {
        .title = "Vault",
        .app_id = "vault",
        .initial_size = {960, 640},
        .draw = app_draw,
        .handle_event = app_handle_event,
        .after_frame = app_after_frame,
        .clipboard = &app->copying.clipboard,
        .user_data = app,
    };
    return ui_run_window(&options);
}

int main(void)
{
    char vault_directory[PATH_MAX];
    protect_memory();

    if (!vault_default_directory(vault_directory, sizeof vault_directory))
    {
        fprintf(stderr, "vault: cannot tell where your home directory is\n");
        return EXIT_FAILURE;
    }
    struct app *app = secret_allocate(sizeof *app);
    if (app == NULL)
    {
        fprintf(stderr, "vault: out of memory\n");
        return EXIT_FAILURE;
    }

    app_start(app, vault_directory, VAULT_COST);
    bool succeeded = run(app);
    app_stop(app);
    secret_free(app, sizeof *app);
    return succeeded ? EXIT_SUCCESS : EXIT_FAILURE;
}
