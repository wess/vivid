#include "../check.h"
#include "../../src/internal.h"

#include <vivid/kit.h>

#include "../../src/kit/ai/ai.h"
#include "../../src/kit/data/data.h"
#include "ai/drive.h"
#include "ai/usage.h"
#include "ai/parts.h"
#include "ai/message.h"
#include "ai/sources.h"
#include "ai/composer.h"
#include "ai/model.h"
#include "ai/store.h"
#include "ai/chat.h"
#include "ai/history.h"

int main(void) {
    usage();
    Vivid *ui = vivid_create(&(VividApp){.title = "AI", .view = view, .update = update}, NULL);
    meters(ui);
    waiting(ui);
    streaming(ui);
    reasoning(ui);
    tools(ui);
    messages(ui);
    citations(ui);
    source_lists(ui);
    composing(ui);
    composing_value(ui);
    picking(ui);
    picking_many(ui);
    settings(ui);
    storing();
    chatting(ui);
    chat_follows(ui);
    chat_folds(ui);
    chat_presses(ui);
    chat_callbacks(ui);
    chat_switches(ui);
    chat_long(ui);
    chat_rests(ui);
    audited(ui);
    vivid_destroy(ui);
    return REPORT("AI");
}
