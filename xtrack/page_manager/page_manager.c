/**
 * @file page_manager.c
 * @brief Page stack lifecycle manager -- route + pool + public API
 *
 * This file manages the page pool (name-to-page registry via vector),
 * implements the public API (push/pop/replace/back_home), and drives
 * the switch transition (pm_switch_to).
 *
 * Animation, state machine execution, and drag-to-pop are in separate
 * files: pm_anim.c, pm_state.c, pm_drag.c.
 */
#include <inttypes.h>
#include "pm_internal.h"
#include "log.h"
#include "uthash/utstack.h"
#include <stdlib.h>
#include <string.h>

#define TAG "page_manager"

/* PageManager default duration; pm_set_global_anim() may override it. */
#define PM_DEFAULT_ANIM_MS 500

static page_t *pm_find_entry(page_manager_t *pm, const char *name)
{
    for (int i = 0; i < pm->page_pool.count; i++) {
        page_t *p = (page_t *)pm->page_pool.items[i];
        if (strcmp(p->name, name) == 0) {
            return p;
        }
    }
    return NULL;
}

/*
 * Copy the caller's stash into the page before the stack or switch state is
 * touched.  A failed allocation therefore leaves the manager usable and the
 * stack unchanged.  Allocate first, then release the old buffer, so a size
 * change failure does not lose the previous stash either.
 */
static bool pm_stash_store(page_t *page, const page_stash_t *stash)
{
    if (stash == NULL || stash->ptr == NULL || stash->size == 0) {
        return true;
    }

    if (page->priv.stash.ptr != NULL && page->priv.stash.size == stash->size) {
        memcpy(page->priv.stash.ptr, stash->ptr, stash->size);
    } else {
        void *buffer = malloc(stash->size);
        if (!buffer) {
            LOG_E(TAG, "stash alloc failed (%" PRIu32 " bytes) for Page(%s)", stash->size,
                  page->name);
            return false;
        }
        memcpy(buffer, stash->ptr, stash->size);
        free(page->priv.stash.ptr);
        page->priv.stash.ptr  = buffer;
        page->priv.stash.size = stash->size;
    }
    LOG_I(TAG, "stash copied (%" PRIu32 " bytes) to Page(%s)", stash->size, page->name);
    return true;
}

static bool pm_switch_to(page_manager_t *pm, page_t *prev, page_t *cur, bool is_push)
{
    if (!pm || !cur) {
        return false;
    }

    pm->is_switch_req = true;
    pm->is_entering   = is_push;

    /* is_entering: cur = target, prev = departing */
    cur->priv.anim.is_entering = true;
    if (prev) {
        prev->priv.anim.is_entering = false;
    }

    /* Determine cur's starting state */
    if (cur->priv.is_cached && cur->root != NULL) {
        LOG_I(TAG, "Page(%s) cached, appear directly", cur->name);
        cur->priv.state = PAGE_STATE_WILL_APPEAR;
    } else if (cur->priv.state == PAGE_STATE_IDLE) {
        cur->priv.state = PAGE_STATE_LOAD;
    } else if (cur->priv.state == PAGE_STATE_WILL_APPEAR) {
        /* Already in appear pipeline (e.g. cached page being restored) */
    } else {
        LOG_W(TAG, "Page(%s) unexpected state %d, forcing LOAD", cur->name, cur->priv.state);
        cur->priv.state = PAGE_STATE_LOAD;
    }

    /* Process prev first (departing), then cur (arriving) */
    if (prev) {
        prev->priv.state = PAGE_STATE_ACTIVITY;
        pm_state_update(pm, prev);
    }

    pm_state_update(pm, cur);

    /* Layer order */
    if (is_push) {
        /* New page on top */
        if (prev && prev->root) {
            lv_obj_move_foreground(prev->root);
        }
        if (cur->root) {
            lv_obj_move_foreground(cur->root);
        }
    } else {
        /* Revealed page underneath, pop page on top (slides out) */
        if (cur->root) {
            lv_obj_move_foreground(cur->root);
        }
        if (prev && prev->root) {
            lv_obj_move_foreground(prev->root);
        }
    }
    return true;
}

void pm_init(page_manager_t *pm)
{
    if (!pm) {
        return;
    }
    memset(pm, 0, sizeof(*pm));
    /* stack = NULL already from memset */
    pm->anim_type          = LOAD_ANIM_OVER_LEFT;
    pm->anim_time          = PM_DEFAULT_ANIM_MS;
    pm->anim_path          = lv_anim_path_ease_out;
    pm->root_default_style = NULL;
}

void pm_install(page_manager_t *pm, page_t *page)
{
    if (!pm || !page || !page->name) {
        return;
    }

    const char *name = page->name;

    /* Check for duplicate name / page pointer */
    for (int i = 0; i < pm->page_pool.count; i++) {
        page_t *p = (page_t *)pm->page_pool.items[i];
        if (p == page) {
            LOG_W(TAG, "pm_install: page %p already registered as '%s'", (void *)page, page->name);
            return;
        }
        if (strcmp(p->name, name) == 0) {
            LOG_W(TAG, "pm_install: name '%s' already registered (page %p)", name, (void *)p);
            return;
        }
    }

    if (vector_push(&pm->page_pool, page) != 0) {
        LOG_E(TAG, "pm_install: vector_push failed");
        return;
    }

    page->manager = pm;

    LOG_I(TAG, "Page(%s) installed", name);
}

void pm_set_global_anim(page_manager_t *pm, load_anim_t anim, uint16_t time, lv_anim_path_cb_t path)
{
    if (!pm) {
        return;
    }
    if (anim >= LOAD_ANIM_LAST) {
        anim = LOAD_ANIM_NONE;
    }
    pm->anim_type = anim;
    pm->anim_time = time;
    pm->anim_path = path;
}

void pm_set_root_default_style(page_manager_t *pm, lv_style_t *style)
{
    if (!pm) {
        return;
    }
    pm->root_default_style = style;
}

page_t *pm_top(page_manager_t *pm)
{
    if (!pm || !pm->stack) {
        return NULL;
    }
    return STACK_TOP(pm->stack);
}

int pm_depth(page_manager_t *pm)
{
    if (!pm || !pm->stack) {
        return 0;
    }
    page_t *tmp;
    int count;
    STACK_COUNT(pm->stack, tmp, count);
    return count;
}

bool pm_push(page_manager_t *pm, const char *name, const page_stash_t *stash)
{
    if (!pm || !name) {
        return false;
    }

    page_t *page = pm_find_entry(pm, name);
    if (!page) {
        LOG_E(TAG, "Page(%s) not installed", name);
        return false;
    }

    if (pm->is_switch_req || pm->busy_count > 0) {
        LOG_W(TAG, "Page(%s) push: switch busy, ignored", name);
        return false;
    }

    /* Check for duplicate */
    for (page_t *iter = pm->stack; iter; iter = iter->next) {
        if (iter == page) {
            LOG_W(TAG, "Page(%s) already on stack", name);
            return false;
        }
    }

    if (!pm_stash_store(page, stash)) {
        return false;
    }

    page_t *prev = STACK_TOP(pm->stack);

    STACK_PUSH(pm->stack, page);

    LOG_I(TAG, "Page(%s) push >> (stash=%s)", name, stash ? "yes" : "no");

    return pm_switch_to(pm, prev, page, true);
}

bool pm_pop(page_manager_t *pm)
{
    if (!pm || !pm->stack) {
        return false;
    }

    if (pm->is_switch_req || pm->busy_count > 0) {
        LOG_W(TAG, "pop: switch busy, ignored");
        return false;
    }

    /* Can't pop the last page */
    if (pm->stack->next == NULL) {
        LOG_W(TAG, "pop: only root page remains");
        return false;
    }

    page_t *old;
    STACK_POP(pm->stack, old);

    /* If using default auto-cache, don't cache the popped page */
    if (!old->priv.disable_auto_cache) {
        old->priv.is_cached = false;
    }

    page_t *cur = STACK_TOP(pm->stack);

    LOG_I(TAG, "Page(%s) pop <<", old->name);

    pm_switch_to(pm, old, cur, false);
    return true;
}

bool pm_replace(page_manager_t *pm, const char *name, const page_stash_t *stash)
{
    if (!pm || !name) {
        return false;
    }

    page_t *page = pm_find_entry(pm, name);
    if (!page) {
        LOG_E(TAG, "Page(%s) not installed", name);
        return false;
    }

    for (page_t *iter = pm->stack; iter; iter = iter->next) {
        if (iter == page) {
            LOG_E(TAG, "Page(%s) already on stack, replace rejected", name);
            return false;
        }
    }

    if (pm->is_switch_req || pm->busy_count > 0) {
        LOG_W(TAG, "Page(%s) replace: switch busy, ignored", name);
        return false;
    }

    if (!pm_stash_store(page, stash)) {
        return false;
    }

    page_t *old = STACK_TOP(pm->stack);

    if (old) {
        old->priv.is_cached          = false;
        old->priv.disable_auto_cache = true;
        STACK_POP(pm->stack, old);
    }

    STACK_PUSH(pm->stack, page);

    LOG_I(TAG, "Page(%s) replace (stash=%s)", name, stash ? "yes" : "no");

    return pm_switch_to(pm, old, page, true);
}

bool pm_back_home(page_manager_t *pm)
{
    if (!pm || !pm->stack) {
        return false;
    }

    if (pm->is_switch_req || pm->busy_count > 0) {
        LOG_W(TAG, "back_home: switch busy, ignored");
        return false;
    }

    if (pm->stack->next == NULL) {
        LOG_W(TAG, "back_home: already at root");
        return false;
    }

    /* Pop all pages above root and force-unload them */
    while (pm->stack != NULL && pm->stack->next != NULL) {
        page_t *p;
        STACK_POP(pm->stack, p);

        /* Run forced lifecycle (synchronous, no animation) */
        if (p->priv.state == PAGE_STATE_ACTIVITY) {
            if (p->vtable.on_will_disappear) {
                p->vtable.on_will_disappear(p);
            }
            if (p->vtable.on_did_disappear) {
                p->vtable.on_did_disappear(p);
            }
        }
        pm_page_unload(p);
    }

    page_t *home = STACK_TOP(pm->stack);

    LOG_I(TAG, "back_home -> Page(%s)", home->name);

    pm_switch_to(pm, NULL, home, false);
    return true;
}
