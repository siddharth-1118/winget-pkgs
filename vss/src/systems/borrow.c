#include "systems/borrow.h"

#include "systems/borrow_diag.h"
#include "systems/mir_cfg.h"
#include "systems/ownership.h"

#include <stdlib.h>
#include <string.h>

#define VSS_MAX_LOANS 64

typedef struct {
    uint64_t active_loans; /* bitmask of loan IDs */
    uint64_t *prov;        /* per-local bitmask of loan IDs + bit 63 for param provenance */
    VSS_OwnershipState *own;
} BorrowState;

#define PROV_PARAM_BIT (1ULL << 63)

bool vss_borrow_places_conflict(const VSS_MirPlace *a, const VSS_MirPlace *b) {
    if (!a || !b) return false;
    if (a->local != b->local) return false;

    size_t min_proj = a->proj_count < b->proj_count ? a->proj_count : b->proj_count;
    for (size_t i = 0; i < min_proj; i++) {
        const VSS_MirProjection *pa = &a->projections[i];
        const VSS_MirProjection *pb = &b->projections[i];
        if (pa->kind == VSS_MIR_PROJ_FIELD && pb->kind == VSS_MIR_PROJ_FIELD) {
            if (strcmp(pa->as.field.name, pb->as.field.name) != 0) {
                return false; /* Disjoint struct fields */
            }
        } else if (pa->kind == VSS_MIR_PROJ_INDEX && pb->kind == VSS_MIR_PROJ_INDEX) {
            /* Conservatively treat dynamic array indices on the same base as potentially aliasing. */
            return true;
        } else if (pa->kind != pb->kind) {
            return true;
        }
    }
    return true; /* Prefix or identical place */
}

static bool has_deref_proj(const VSS_MirPlace *p) {
    for (size_t i = 0; i < p->proj_count; i++) {
        if (p->projections[i].kind == VSS_MIR_PROJ_DEREF) return true;
    }
    return false;
}

static int find_loan_index(const VSS_Loan *loans, size_t loan_count, VSS_MirLocalId origin_local, const VSS_MirPlace *place, bool is_mut, int line) {
    for (size_t i = 0; i < loan_count; i++) {
        if (loans[i].origin_local == origin_local &&
            loans[i].is_mut == is_mut &&
            loans[i].line == line &&
            loans[i].borrowed_place.local == place->local) {
            return (int)i;
        }
    }
    return -1;
}

static void expire_dead_local_loans(const VSS_MirFunction *fn,
                                    VSS_MirLocalId dead_local,
                                    BorrowState *st,
                                    size_t loan_count) {
    st->prov[dead_local] = 0;
    /* Recompute active_loans as union of provenance still held by live locals. */
    uint64_t live_loans = 0;
    for (size_t l = 0; l < fn->local_count; l++) {
        if (l == dead_local) continue;
        live_loans |= (st->prov[l] & ~PROV_PARAM_BIT);
    }
    uint64_t mask = (loan_count >= 64) ? ~0ULL : ((1ULL << loan_count) - 1ULL);
    st->active_loans &= (live_loans & mask);
}

static void check_place_conflict(const VSS_MirFunction *fn,
                                 const VSS_Loan *loans,
                                 size_t loan_count,
                                 const BorrowState *st,
                                 const VSS_MirPlace *place,
                                 bool is_write_or_move,
                                 const char *op_desc,
                                 VSS_TypeDiagList *diags,
                                 int line,
                                 int col,
                                 bool emit_diags) {
    if (!place || place->local >= fn->local_count) return;
    if (has_deref_proj(place)) {
        /* Access through a reference: verify if writing through an immutable loan provenance. */
        if (is_write_or_move) {
            uint64_t pmask = st->prov[place->local] & ~PROV_PARAM_BIT;
            for (size_t i = 0; i < loan_count; i++) {
                if ((pmask & (1ULL << i)) && !loans[i].is_mut) {
                    if (emit_diags) {
                        vss_type_diag_emit(diags, "E0312", line, col, "edit", "view",
                                           "Cannot mutate through immutable 'view' reference '%s'.",
                                           fn->locals[place->local].name);
                    }
                    return;
                }
            }
        }
        return;
    }

    for (size_t i = 0; i < loan_count; i++) {
        if (!(st->active_loans & (1ULL << i))) continue;
        const VSS_Loan *ln = &loans[i];
        if (!vss_borrow_places_conflict(place, &ln->borrowed_place)) continue;

        /* Reading directly conflicts with active `edit` loan; writing/moving conflicts with any active loan. */
        if (ln->is_mut || is_write_or_move) {
            if (emit_diags) {
                vss_borrow_diag_conflict(diags, fn, "E0314", line, col, place, op_desc,
                                         ln->is_mut, ln->line, ln->col,
                                         "End the borrow before accessing or mutating the owner.");
            }
            return;
        }
    }
}

static void check_operand_borrow(const VSS_MirFunction *fn,
                                 const VSS_Loan *loans,
                                 size_t loan_count,
                                 BorrowState *st,
                                 const VSS_MirOperand *op,
                                 VSS_TypeDiagList *diags,
                                 int line,
                                 int col,
                                 bool emit_diags) {
    if (!op || op->kind == VSS_MIR_OP_CONST) return;
    const VSS_MirPlace *p = &op->as.place;
    if (p->local >= fn->local_count) return;

    if (op->kind == VSS_MIR_OP_MOVE) {
        check_place_conflict(fn, loans, loan_count, st, p, true, "Cannot move", diags, line, col, emit_diags);
        if (!has_deref_proj(p) && p->proj_count == 0) {
            st->own[p->local] = VSS_OWN_MOVED;
        }
    } else {
        check_place_conflict(fn, loans, loan_count, st, p, false, "Cannot read", diags, line, col, emit_diags);
    }
}

static void transfer_borrow_block(const VSS_MirFunction *fn,
                                  const VSS_MirBasicBlock *bb,
                                  const VSS_Loan *loans,
                                  size_t loan_count,
                                  size_t ref_param_count,
                                  BorrowState *st,
                                  VSS_TypeDiagList *diags,
                                  bool emit_diags) {
    for (size_t i = 0; i < bb->stmt_count; i++) {
        const VSS_MirStmt *s = &bb->stmts[i];
        switch (s->kind) {
            case VSS_MIR_STMT_STORAGE_LIVE:
                if (s->as.storage.local < fn->local_count) {
                    st->own[s->as.storage.local] = VSS_OWN_UNINIT;
                    st->prov[s->as.storage.local] = 0;
                }
                break;
            case VSS_MIR_STMT_STORAGE_DEAD:
                if (s->as.storage.local < fn->local_count) {
                    expire_dead_local_loans(fn, s->as.storage.local, st, loan_count);
                    st->own[s->as.storage.local] = VSS_OWN_UNINIT;
                }
                break;
            case VSS_MIR_STMT_DROP: {
                VSS_MirLocalId lid = s->as.drop.place.local;
                if (lid < fn->local_count) {
                    if (st->own[lid] == VSS_OWN_INIT || st->own[lid] == VSS_OWN_MAYBE_MOVED) {
                        for (size_t l = 0; l < loan_count; l++) {
                            if (!(st->active_loans & (1ULL << l))) continue;
                            if (vss_borrow_places_conflict(&s->as.drop.place, &loans[l].borrowed_place)) {
                                if (emit_diags) {
                                    vss_borrow_diag_conflict(diags, fn, "E0315", s->line, s->col,
                                                             &s->as.drop.place, "Cannot drop",
                                                             loans[l].is_mut, loans[l].line, loans[l].col,
                                                             "Ensure reference expires before owner is dropped.");
                                }
                                break;
                            }
                        }
                        st->own[lid] = VSS_OWN_DROPPED;
                    }
                }
                break;
            }
            case VSS_MIR_STMT_ASSIGN: {
                const VSS_MirPlace *dst = &s->as.assign.dest;
                const VSS_MirRvalue *rv = &s->as.assign.rvalue;

                if (rv->kind == VSS_MIR_RVAL_REF) {
                    const VSS_MirPlace *bp = &rv->as.ref.place;
                    bool is_mut = rv->as.ref.is_mut;
                    if (bp->local < fn->local_count) {
                        /* 1. Ownership check: cannot borrow uninit/moved/maybe-moved/dropped value */
                        VSS_OwnershipState os = st->own[bp->local];
                        if (os != VSS_OWN_INIT) {
                            if (emit_diags) {
                                char pbuf[128];
                                vss_borrow_format_place(fn, bp, pbuf, sizeof(pbuf));
                                vss_type_diag_emit(diags, "E0313", s->line, s->col, NULL, NULL,
                                                   "Cannot borrow '%s' because it is uninitialized, moved, or dropped.",
                                                   pbuf);
                            }
                        } else {
                            /* 2. Check conflicting active loans on bp */
                            for (size_t l = 0; l < loan_count; l++) {
                                if (!(st->active_loans & (1ULL << l))) continue;
                                if (!vss_borrow_places_conflict(bp, &loans[l].borrowed_place)) continue;
                                if (is_mut || loans[l].is_mut) {
                                    if (emit_diags) {
                                        vss_borrow_diag_conflict(diags, fn, "E0311", s->line, s->col, bp,
                                                                 is_mut ? "Cannot borrow 'edit'" : "Cannot borrow 'view'",
                                                                 loans[l].is_mut, loans[l].line, loans[l].col,
                                                                 "Use non-overlapping scopes or disjoint fields.");
                                    }
                                    break;
                                }
                            }
                        }
                        /* 3. Record loan active & provenance */
                        int lid = find_loan_index(loans, loan_count, dst->local, bp, is_mut, s->line);
                        if (lid >= 0 && (size_t)lid < VSS_MAX_LOANS) {
                            st->active_loans |= (1ULL << lid);
                            if (dst->local < fn->local_count) {
                                st->prov[dst->local] = (1ULL << lid);
                            }
                        }
                    }
                } else {
                    /* Evaluate RHS operands */
                    switch (rv->kind) {
                        case VSS_MIR_RVAL_USE:
                            check_operand_borrow(fn, loans, loan_count, st, &rv->as.use, diags, s->line, s->col, emit_diags);
                            break;
                        case VSS_MIR_RVAL_BINARY:
                            check_operand_borrow(fn, loans, loan_count, st, &rv->as.binary.left, diags, s->line, s->col, emit_diags);
                            check_operand_borrow(fn, loans, loan_count, st, &rv->as.binary.right, diags, s->line, s->col, emit_diags);
                            break;
                        case VSS_MIR_RVAL_UNARY:
                            check_operand_borrow(fn, loans, loan_count, st, &rv->as.unary.operand, diags, s->line, s->col, emit_diags);
                            break;
                        case VSS_MIR_RVAL_CAST:
                            check_operand_borrow(fn, loans, loan_count, st, &rv->as.cast.operand, diags, s->line, s->col, emit_diags);
                            break;
                        case VSS_MIR_RVAL_ARRAY:
                        case VSS_MIR_RVAL_TUPLE:
                            for (size_t k = 0; k < rv->as.aggregate.count; k++) {
                                check_operand_borrow(fn, loans, loan_count, st, &rv->as.aggregate.elems[k], diags, s->line, s->col, emit_diags);
                            }
                            break;
                        case VSS_MIR_RVAL_STRUCT_INIT:
                            for (size_t k = 0; k < rv->as.struct_init.count; k++) {
                                check_operand_borrow(fn, loans, loan_count, st, &rv->as.struct_init.fields[k], diags, s->line, s->col, emit_diags);
                            }
                            break;
                        case VSS_MIR_RVAL_OPTION_SOME:
                            check_operand_borrow(fn, loans, loan_count, st, &rv->as.option_some.inner, diags, s->line, s->col, emit_diags);
                            break;
                        default:
                            break;
                    }

                    /* Check write conflict on dst (if writing to an existing initialized variable or deref) */
                    if (dst->local < fn->local_count) {
                        if (has_deref_proj(dst) || st->own[dst->local] == VSS_OWN_INIT) {
                            check_place_conflict(fn, loans, loan_count, st, dst, true, "Cannot assign to", diags, s->line, s->col, emit_diags);
                        }
                        if (dst->proj_count == 0) {
                            st->own[dst->local] = VSS_OWN_INIT;
                            /* Propagate reference provenance when assigning ref = other_ref */
                            if (rv->kind == VSS_MIR_RVAL_USE &&
                                (rv->as.use.kind == VSS_MIR_OP_COPY || rv->as.use.kind == VSS_MIR_OP_MOVE) &&
                                rv->as.use.as.place.local < fn->local_count) {
                                uint64_t src_prov = st->prov[rv->as.use.as.place.local];
                                st->prov[dst->local] = src_prov;
                                /* Lexical lifetime check: ref cannot outlive borrowed owner's scope */
                                uint64_t local_bits = src_prov & ~PROV_PARAM_BIT;
                                for (size_t l = 0; l < loan_count; l++) {
                                    if (local_bits & (1ULL << l)) {
                                        if (fn->locals[dst->local].scope_depth < loans[l].owner_scope_depth) {
                                            if (emit_diags) {
                                                char pbuf[128];
                                                vss_borrow_format_place(fn, &loans[l].borrowed_place, pbuf, sizeof(pbuf));
                                                vss_type_diag_emit(diags, "E0320", s->line, s->col, NULL, NULL,
                                                                   "Borrowed value '%s' does not live long enough for '%s'.",
                                                                   pbuf, fn->locals[dst->local].name);
                                            }
                                        }
                                    }
                                }
                            } else {
                                st->prov[dst->local] = 0;
                            }
                        }
                    }
                }
                break;
            }
            case VSS_MIR_STMT_NOP:
                break;
        }
    }

    const VSS_MirTerminator *t = &bb->terminator;
    switch (t->kind) {
        case VSS_MIR_TERM_SWITCH_BOOL:
            check_operand_borrow(fn, loans, loan_count, st, &t->as.switch_bool.cond, diags, t->line, t->col, emit_diags);
            break;
        case VSS_MIR_TERM_CALL: {
            uint64_t passed_prov = 0;
            for (size_t i = 0; i < t->as.call.arg_count; i++) {
                check_operand_borrow(fn, loans, loan_count, st, &t->as.call.args[i], diags, t->line, t->col, emit_diags);
                if (t->as.call.args[i].kind == VSS_MIR_OP_COPY || t->as.call.args[i].kind == VSS_MIR_OP_MOVE) {
                    VSS_MirLocalId al = t->as.call.args[i].as.place.local;
                    if (al < fn->local_count) {
                        passed_prov |= st->prov[al];
                    }
                }
            }
            /* Expire temporary borrow arguments created solely for this call. */
            for (size_t i = 0; i < t->as.call.arg_count; i++) {
                if (t->as.call.args[i].kind == VSS_MIR_OP_COPY || t->as.call.args[i].kind == VSS_MIR_OP_MOVE) {
                    VSS_MirLocalId al = t->as.call.args[i].as.place.local;
                    if (al < fn->local_count && fn->locals[al].is_temp) {
                        expire_dead_local_loans(fn, al, st, loan_count);
                    }
                }
            }
            if (t->as.call.has_dest && t->as.call.dest.local < fn->local_count) {
                VSS_MirLocalId dl = t->as.call.dest.local;
                st->own[dl] = VSS_OWN_INIT;
                if (fn->locals[dl].type && fn->locals[dl].type->kind == VSS_SYS_TYPE_REF) {
                    /* Returned ref inherits provenance from borrowed args + param bit */
                    st->prov[dl] = passed_prov | PROV_PARAM_BIT;
                    uint64_t mask = (loan_count >= 64) ? ~0ULL : ((1ULL << loan_count) - 1ULL);
                    st->active_loans |= (passed_prov & mask);
                } else {
                    st->prov[dl] = 0;
                }
            }
            break;
        }
        case VSS_MIR_TERM_RETURN:
            if (t->as.ret.has_value && fn->return_type && fn->return_type->kind == VSS_SYS_TYPE_REF) {
                if (t->as.ret.value.kind == VSS_MIR_OP_COPY || t->as.ret.value.kind == VSS_MIR_OP_MOVE) {
                    VSS_MirLocalId rl = t->as.ret.value.as.place.local;
                    if (rl < fn->local_count) {
                        uint64_t pmask = st->prov[rl];
                        if (pmask & ~PROV_PARAM_BIT) {
                            if (emit_diags) {
                                vss_type_diag_emit(diags, "E0320", t->line, t->col, NULL, NULL,
                                                   "Cannot return reference to local variable.");
                            }
                        } else if ((pmask & PROV_PARAM_BIT) && ref_param_count > 1) {
                            if (emit_diags) {
                                vss_type_diag_emit(diags, "E0321", t->line, t->col, NULL, NULL,
                                                   "Ambiguous returned reference lifetime with %zu reference parameters.",
                                                   ref_param_count);
                            }
                        }
                    }
                }
            }
            break;
        default:
            break;
    }
}

bool vss_borrow_check_function(const VSS_MirFunction *fn, VSS_TypeDiagList *diags) {
    if (!fn || fn->block_count == 0 || fn->local_count == 0) return true;

    /* 1. Collect all borrow creation sites (loans) in the function. */
    VSS_Loan loans[VSS_MAX_LOANS];
    size_t loan_count = 0;
    for (size_t b = 0; b < fn->block_count; b++) {
        const VSS_MirBasicBlock *bb = &fn->blocks[b];
        for (size_t s = 0; s < bb->stmt_count; s++) {
            const VSS_MirStmt *st = &bb->stmts[s];
            if (st->kind == VSS_MIR_STMT_ASSIGN && st->as.assign.rvalue.kind == VSS_MIR_RVAL_REF) {
                if (loan_count >= VSS_MAX_LOANS) break;
                VSS_Loan *ln = &loans[loan_count];
                ln->id = (uint32_t)loan_count;
                ln->is_mut = st->as.assign.rvalue.as.ref.is_mut;
                ln->borrowed_place = st->as.assign.rvalue.as.ref.place;
                ln->origin_local = st->as.assign.dest.local;
                ln->owner_scope_depth = (ln->borrowed_place.local < fn->local_count)
                                            ? fn->locals[ln->borrowed_place.local].scope_depth
                                            : 0;
                ln->line = st->line;
                ln->col = st->col;
                loan_count++;
            }
        }
    }

    size_t ref_param_count = 0;
    for (size_t l = 0; l < fn->local_count; l++) {
        if (fn->locals[l].is_param && fn->locals[l].type && fn->locals[l].type->kind == VSS_SYS_TYPE_REF) {
            ref_param_count++;
        }
    }

    VSS_MirCfg cfg;
    vss_mir_cfg_build(&cfg, fn);

    size_t nb = fn->block_count;
    size_t nl = fn->local_count;

    uint64_t *in_loans = (uint64_t *)calloc(nb, sizeof(uint64_t));
    uint64_t *out_loans = (uint64_t *)calloc(nb, sizeof(uint64_t));
    uint64_t *in_prov = (uint64_t *)calloc(nb * nl, sizeof(uint64_t));
    uint64_t *out_prov = (uint64_t *)calloc(nb * nl, sizeof(uint64_t));
    VSS_OwnershipState *in_own = (VSS_OwnershipState *)calloc(nb * nl, sizeof(VSS_OwnershipState));
    VSS_OwnershipState *out_own = (VSS_OwnershipState *)calloc(nb * nl, sizeof(VSS_OwnershipState));
    bool *has_out = (bool *)calloc(nb, sizeof(bool));

    for (size_t l = 0; l < nl; l++) {
        in_own[fn->entry_bb * nl + l] = fn->locals[l].is_param ? VSS_OWN_INIT : VSS_OWN_UNINIT;
        if (fn->locals[l].is_param && fn->locals[l].type && fn->locals[l].type->kind == VSS_SYS_TYPE_REF) {
            in_prov[fn->entry_bb * nl + l] = PROV_PARAM_BIT;
        }
    }

    BorrowState work;
    work.prov = (uint64_t *)calloc(nl, sizeof(uint64_t));
    work.own = (VSS_OwnershipState *)calloc(nl, sizeof(VSS_OwnershipState));

    /* Phase 1: Fixed-point iteration */
    bool changed = true;
    size_t max_iters = nb * 4 + 8;
    size_t iter = 0;
    while (changed && iter < max_iters) {
        changed = false;
        iter++;
        for (size_t r = 0; r < cfg.rpo_count; r++) {
            VSS_MirBlockId bb = cfg.rpo_order[r];
            if (bb != fn->entry_bb) {
                bool first = true;
                for (size_t p = 0; p < cfg.preds[bb].count; p++) {
                    VSS_MirBlockId pred = cfg.preds[bb].items[p];
                    if (!cfg.reachable[pred] || !has_out[pred]) continue;
                    if (first) {
                        in_loans[bb] = out_loans[pred];
                        memcpy(&in_prov[bb * nl], &out_prov[pred * nl], nl * sizeof(uint64_t));
                        memcpy(&in_own[bb * nl], &out_own[pred * nl], nl * sizeof(VSS_OwnershipState));
                        first = false;
                    } else {
                        in_loans[bb] |= out_loans[pred];
                        for (size_t l = 0; l < nl; l++) {
                            in_prov[bb * nl + l] |= out_prov[pred * nl + l];
                            in_own[bb * nl + l] = vss_ownership_join(in_own[bb * nl + l], out_own[pred * nl + l]);
                        }
                    }
                }
            }

            work.active_loans = in_loans[bb];
            memcpy(work.prov, &in_prov[bb * nl], nl * sizeof(uint64_t));
            memcpy(work.own, &in_own[bb * nl], nl * sizeof(VSS_OwnershipState));
            transfer_borrow_block(fn, &fn->blocks[bb], loans, loan_count, ref_param_count, &work, diags, false);

            if (!has_out[bb] ||
                out_loans[bb] != work.active_loans ||
                memcmp(&out_prov[bb * nl], work.prov, nl * sizeof(uint64_t)) != 0 ||
                memcmp(&out_own[bb * nl], work.own, nl * sizeof(VSS_OwnershipState)) != 0) {
                out_loans[bb] = work.active_loans;
                memcpy(&out_prov[bb * nl], work.prov, nl * sizeof(uint64_t));
                memcpy(&out_own[bb * nl], work.own, nl * sizeof(VSS_OwnershipState));
                has_out[bb] = true;
                changed = true;
            }
        }
    }

    /* Phase 2: Emit diagnostics */
    size_t prev_errs = diags ? diags->count : 0;
    for (size_t r = 0; r < cfg.rpo_count; r++) {
        VSS_MirBlockId bb = cfg.rpo_order[r];
        work.active_loans = in_loans[bb];
        memcpy(work.prov, &in_prov[bb * nl], nl * sizeof(uint64_t));
        memcpy(work.own, &in_own[bb * nl], nl * sizeof(VSS_OwnershipState));
        transfer_borrow_block(fn, &fn->blocks[bb], loans, loan_count, ref_param_count, &work, diags, true);
    }
    bool ok = !diags || (diags->count == prev_errs);

    free(work.own);
    free(work.prov);
    free(has_out);
    free(out_own);
    free(in_own);
    free(out_prov);
    free(in_prov);
    free(out_loans);
    free(in_loans);
    vss_mir_cfg_free(&cfg);
    return ok;
}

bool vss_borrow_check_program(const VSS_MirProgram *prog, VSS_TypeDiagList *diags) {
    if (!prog) return true;
    bool ok = true;
    for (size_t i = 0; i < prog->func_count; i++) {
        if (!vss_borrow_check_function(prog->functions[i], diags)) {
            ok = false;
        }
    }
    return ok;
}
