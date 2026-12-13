#include "systems/backend.h"

#include "systems/cranelift_bridge.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool map_sys_type(const VSS_SysType *t, VssClType *out_ty) {
    if (!t) return false;
    switch (t->kind) {
        case VSS_SYS_TYPE_UNIT: *out_ty = VSS_CL_TYPE_UNIT; return true;
        case VSS_SYS_TYPE_BOOL: *out_ty = VSS_CL_TYPE_BOOL; return true;
        case VSS_SYS_TYPE_I8:   *out_ty = VSS_CL_TYPE_I8;   return true;
        case VSS_SYS_TYPE_I16:  *out_ty = VSS_CL_TYPE_I16;  return true;
        case VSS_SYS_TYPE_I32:  *out_ty = VSS_CL_TYPE_I32;  return true;
        case VSS_SYS_TYPE_I64:  *out_ty = VSS_CL_TYPE_I64;  return true;
        case VSS_SYS_TYPE_U8:   *out_ty = VSS_CL_TYPE_U8;   return true;
        case VSS_SYS_TYPE_U16:  *out_ty = VSS_CL_TYPE_U16;  return true;
        case VSS_SYS_TYPE_U32:  *out_ty = VSS_CL_TYPE_U32;  return true;
        case VSS_SYS_TYPE_U64:  *out_ty = VSS_CL_TYPE_U64;  return true;
        case VSS_SYS_TYPE_F32:  *out_ty = VSS_CL_TYPE_F32;  return true;
        case VSS_SYS_TYPE_F64:  *out_ty = VSS_CL_TYPE_F64;  return true;
        case VSS_SYS_TYPE_REF: {
            VssClType inner_ty;
            if (!map_sys_type(t->as.ref.inner, &inner_ty)) return false;
            *out_ty = VSS_CL_TYPE_PTR;
            return true;
        }
        default:
            return false;
    }
}

static bool map_bin_op(VSS_TokenType tok, uint32_t *out_op) {
    switch (tok) {
        case VSS_TOKEN_PLUS:        *out_op = VSS_CL_BIN_ADD; return true;
        case VSS_TOKEN_MINUS:       *out_op = VSS_CL_BIN_SUB; return true;
        case VSS_TOKEN_STAR:        *out_op = VSS_CL_BIN_MUL; return true;
        case VSS_TOKEN_SLASH:       *out_op = VSS_CL_BIN_DIV; return true;
        case VSS_TOKEN_PERCENT:     *out_op = VSS_CL_BIN_REM; return true;
        case VSS_TOKEN_SAME_AS:     *out_op = VSS_CL_BIN_EQ;  return true;
        case VSS_TOKEN_NOT_SAME_AS: *out_op = VSS_CL_BIN_NE;  return true;
        case VSS_TOKEN_BELOW:       *out_op = VSS_CL_BIN_LT;  return true;
        case VSS_TOKEN_AT_MOST:     *out_op = VSS_CL_BIN_LE;  return true;
        case VSS_TOKEN_ABOVE:       *out_op = VSS_CL_BIN_GT;  return true;
        case VSS_TOKEN_AT_LEAST:    *out_op = VSS_CL_BIN_GE;  return true;
        case VSS_TOKEN_AND:         *out_op = VSS_CL_BIN_AND; return true;
        case VSS_TOKEN_OR:          *out_op = VSS_CL_BIN_OR;  return true;
        default: return false;
    }
}

static bool map_operand(const VSS_MirFunction *fn,
                        const VSS_MirOperand *op,
                        VssClOperand *out_op,
                        VSS_TypeDiagList *diags,
                        int line,
                        int col) {
    memset(out_op, 0, sizeof(*out_op));
    if (!op) return false;
    if (op->kind == VSS_MIR_OP_CONST) {
        const VSS_MirConstant *c = &op->as.constant;
        switch (c->kind) {
            case VSS_MIR_CONST_UNIT:
                out_op->kind = VSS_CL_OP_CONST_UNIT;
                out_op->ty = VSS_CL_TYPE_UNIT;
                return true;
            case VSS_MIR_CONST_BOOL:
                out_op->kind = VSS_CL_OP_CONST_BOOL;
                out_op->ty = VSS_CL_TYPE_BOOL;
                out_op->bool_val = c->val.boolean ? 1 : 0;
                return true;
            case VSS_MIR_CONST_INT: {
                VssClType ct = VSS_CL_TYPE_I64;
                if (c->type && !map_sys_type(c->type, &ct)) {
                    vss_type_diag_emit(diags, "E0701", line, col, NULL, NULL,
                                       "Unsupported integer constant type in M9 native backend.");
                    return false;
                }
                out_op->kind = VSS_CL_OP_CONST_INT;
                out_op->ty = ct;
                out_op->int_val = c->val.i64;
                return true;
            }
            case VSS_MIR_CONST_FLOAT: {
                VssClType ft = VSS_CL_TYPE_F64;
                if (c->type && !map_sys_type(c->type, &ft)) {
                    vss_type_diag_emit(diags, "E0701", line, col, NULL, NULL,
                                       "Unsupported float constant type in M9 native backend.");
                    return false;
                }
                out_op->kind = VSS_CL_OP_CONST_FLOAT;
                out_op->ty = ft;
                out_op->float_val = c->val.f64;
                return true;
            }
            case VSS_MIR_CONST_TEXT:
                vss_type_diag_emit(diags, "E0702", line, col, NULL, NULL,
                                   "Unsupported MIR constant 'CONST_TEXT' in M9 native backend.");
                return false;
        }
    }

    const VSS_MirPlace *p = &op->as.place;
    if (p->local >= fn->local_count) {
        vss_type_diag_emit(diags, "E0702", line, col, NULL, NULL,
                           "Invalid MIR local id %u in M9 native backend.", p->local);
        return false;
    }
    if (p->proj_count > 0) {
        vss_type_diag_emit(diags, "E0702", line, col, NULL, NULL,
                           "Unsupported projected operand on '%s' in M9 native backend.",
                           fn->locals[p->local].name ? fn->locals[p->local].name : "_");
        return false;
    }
    VssClType lt = VSS_CL_TYPE_UNIT;
    if (!map_sys_type(fn->locals[p->local].type, &lt)) {
        char tbuf[128];
        vss_sys_type_to_string(fn->locals[p->local].type, tbuf, sizeof(tbuf));
        vss_type_diag_emit(diags, "E0701", line, col, NULL, NULL,
                           "Unsupported local type '%s' for '%s' in M9 native backend.",
                           tbuf, fn->locals[p->local].name ? fn->locals[p->local].name : "_");
        return false;
    }
    out_op->kind = (op->kind == VSS_MIR_OP_MOVE) ? VSS_CL_OP_MOVE_LOCAL : VSS_CL_OP_COPY_LOCAL;
    out_op->ty = lt;
    out_op->local = p->local;
    return true;
}

/* ---- Cranelift Backend Implementation ---- */

typedef struct {
    VssClContext *cl;
    bool declared_say_i64;
    bool declared_say_u64;
    bool declared_say_f64;
    bool declared_say_bool;
} CraneliftBackendCtx;

static void emit_bridge_err(VSS_TypeDiagList *diags, const char *code, int line, int col, char *err) {
    vss_type_diag_emit(diags, code, line, col, NULL, NULL, "%s", err ? err : "Unknown Cranelift bridge error.");
    if (err) vss_cl_free_string(err);
}

static bool ensure_say_helper(CraneliftBackendCtx *ctx,
                              VssClType arg_ty,
                              const char **out_sym,
                              VSS_TypeDiagList *diags,
                              int line,
                              int col) {
    bool *flag = NULL;
    const char *sym = NULL;
    uint32_t pty = arg_ty;

    if (arg_ty == VSS_CL_TYPE_BOOL) {
        sym = "__vss_say_bool";
        flag = &ctx->declared_say_bool;
    } else if (arg_ty == VSS_CL_TYPE_F32 || arg_ty == VSS_CL_TYPE_F64) {
        sym = "__vss_say_f64";
        pty = VSS_CL_TYPE_F64;
        flag = &ctx->declared_say_f64;
    } else if (arg_ty == VSS_CL_TYPE_U8 || arg_ty == VSS_CL_TYPE_U16 ||
               arg_ty == VSS_CL_TYPE_U32 || arg_ty == VSS_CL_TYPE_U64) {
        sym = "__vss_say_u64";
        pty = VSS_CL_TYPE_U64;
        flag = &ctx->declared_say_u64;
    } else if (arg_ty == VSS_CL_TYPE_I8 || arg_ty == VSS_CL_TYPE_I16 ||
               arg_ty == VSS_CL_TYPE_I32 || arg_ty == VSS_CL_TYPE_I64) {
        sym = "__vss_say_i64";
        pty = VSS_CL_TYPE_I64;
        flag = &ctx->declared_say_i64;
    } else {
        vss_type_diag_emit(diags, "E0702", line, col, NULL, NULL,
                           "Unsupported 'say' argument type in M9 native backend.");
        return false;
    }

    if (!*flag) {
        VssClFuncDecl decl;
        decl.name = sym;
        decl.param_tys = &pty;
        decl.param_count = 1;
        decl.return_ty = VSS_CL_TYPE_UNIT;
        decl.is_external = 1;
        char *err = NULL;
        if (!vss_cl_declare_function(ctx->cl, &decl, &err)) {
            emit_bridge_err(diags, "E0703", line, col, err);
            return false;
        }
        *flag = true;
    }
    *out_sym = sym;
    return true;
}

static bool cl_backend_init(const VSS_TargetConfig *target,
                            const char *module_name,
                            void **out_ctx,
                            VSS_TypeDiagList *diags) {
    char *err = NULL;
    VssClContext *cl = vss_cl_context_create(target->triple, module_name, target->is_pic ? 1 : 0, &err);
    if (!cl) {
        emit_bridge_err(diags, "E0703", 0, 0, err);
        return false;
    }
    CraneliftBackendCtx *bctx = (CraneliftBackendCtx *)calloc(1, sizeof(CraneliftBackendCtx));
    bctx->cl = cl;
    *out_ctx = bctx;
    return true;
}

static bool cl_backend_declare_global(void *raw_ctx,
                                      const char *name,
                                      size_t size,
                                      size_t align,
                                      bool is_mut,
                                      VSS_TypeDiagList *diags) {
    CraneliftBackendCtx *bctx = (CraneliftBackendCtx *)raw_ctx;
    VssClGlobalDecl decl = { name, size, align, is_mut ? 1 : 0 };
    char *err = NULL;
    if (!vss_cl_declare_global(bctx->cl, &decl, &err)) {
        emit_bridge_err(diags, "E0703", 0, 0, err);
        return false;
    }
    return true;
}

static bool cl_backend_declare_function(void *raw_ctx,
                                        const VSS_BackendFuncSig *sig,
                                        VSS_TypeDiagList *diags) {
    CraneliftBackendCtx *bctx = (CraneliftBackendCtx *)raw_ctx;
    uint32_t *ptys = sig->param_count > 0 ? (uint32_t *)calloc(sig->param_count, sizeof(uint32_t)) : NULL;
    for (size_t i = 0; i < sig->param_count; i++) {
        VssClType pt = VSS_CL_TYPE_UNIT;
        if (!map_sys_type(sig->param_types[i], &pt)) {
            char tbuf[128];
            vss_sys_type_to_string(sig->param_types[i], tbuf, sizeof(tbuf));
            vss_type_diag_emit(diags, "E0701", 0, 0, NULL, NULL,
                               "Unsupported parameter type '%s' in function '%s'.", tbuf, sig->name);
            free(ptys);
            return false;
        }
        ptys[i] = pt;
    }
    VssClType rty = VSS_CL_TYPE_UNIT;
    if (!map_sys_type(sig->return_type, &rty)) {
        char tbuf[128];
        vss_sys_type_to_string(sig->return_type, tbuf, sizeof(tbuf));
        vss_type_diag_emit(diags, "E0701", 0, 0, NULL, NULL,
                           "Unsupported return type '%s' in function '%s'.", tbuf, sig->name);
        free(ptys);
        return false;
    }

    VssClFuncDecl decl = {
        sig->name,
        ptys,
        sig->param_count,
        rty,
        sig->is_external ? 1 : 0
    };
    char *err = NULL;
    bool ok = vss_cl_declare_function(bctx->cl, &decl, &err) != 0;
    free(ptys);
    if (!ok) emit_bridge_err(diags, "E0703", 0, 0, err);
    return ok;
}

static bool cl_backend_compile_function(void *raw_ctx,
                                        const VSS_MirFunction *fn,
                                        VSS_TypeDiagList *diags) {
    CraneliftBackendCtx *bctx = (CraneliftBackendCtx *)raw_ctx;
    VssClType ret_ty = VSS_CL_TYPE_UNIT;
    if (!map_sys_type(fn->return_type, &ret_ty)) {
        vss_type_diag_emit(diags, "E0701", fn->line, fn->col, NULL, NULL,
                           "Unsupported return type in function '%s'.", fn->name);
        return false;
    }

    VssClLocal *cl_locals = fn->local_count > 0 ? (VssClLocal *)calloc(fn->local_count, sizeof(VssClLocal)) : NULL;
    for (size_t i = 0; i < fn->local_count; i++) {
        VssClType lt = VSS_CL_TYPE_UNIT;
        if (!map_sys_type(fn->locals[i].type, &lt)) {
            char tbuf[128];
            vss_sys_type_to_string(fn->locals[i].type, tbuf, sizeof(tbuf));
            vss_type_diag_emit(diags, "E0701", fn->locals[i].decl_line, fn->locals[i].decl_col, NULL, NULL,
                               "Unsupported local type '%s' for '%s' in M9 native backend.",
                               tbuf, fn->locals[i].name ? fn->locals[i].name : "_");
            free(cl_locals);
            return false;
        }
        cl_locals[i].id = fn->locals[i].id;
        cl_locals[i].ty = lt;
        cl_locals[i].is_param = fn->locals[i].is_param ? 1 : 0;
        cl_locals[i].needs_stack_slot = 0;
    }

    VssClBlock *cl_blocks = fn->block_count > 0 ? (VssClBlock *)calloc(fn->block_count, sizeof(VssClBlock)) : NULL;
    VssClOperand **call_arg_allocs = fn->block_count > 0 ? (VssClOperand **)calloc(fn->block_count, sizeof(VssClOperand *)) : NULL;
    bool ok = true;

    for (size_t b = 0; b < fn->block_count && ok; b++) {
        const VSS_MirBasicBlock *bb = &fn->blocks[b];
        cl_blocks[b].id = bb->id;
        cl_blocks[b].stmt_count = bb->stmt_count;
        cl_blocks[b].stmts = bb->stmt_count > 0 ? (VssClStmt *)calloc(bb->stmt_count, sizeof(VssClStmt)) : NULL;
        VssClStmt *out_stmts = (VssClStmt *)cl_blocks[b].stmts;

        for (size_t s = 0; s < bb->stmt_count && ok; s++) {
            const VSS_MirStmt *st = &bb->stmts[s];
            out_stmts[s].line = st->line;
            out_stmts[s].col = st->col;

            switch (st->kind) {
                case VSS_MIR_STMT_STORAGE_LIVE:
                case VSS_MIR_STMT_STORAGE_DEAD:
                case VSS_MIR_STMT_NOP:
                    out_stmts[s].kind = VSS_CL_STMT_NOP;
                    break;

                case VSS_MIR_STMT_DROP: {
                    VSS_MirLocalId lid = st->as.drop.place.local;
                    VssClType dummy;
                    if (st->as.drop.place.proj_count > 0 || lid >= fn->local_count ||
                        !map_sys_type(fn->locals[lid].type, &dummy)) {
                        vss_type_diag_emit(diags, "E0702", st->line, st->col, NULL, NULL,
                                           "Unsupported MIR DROP instruction in M9 native backend.");
                        ok = false;
                    } else {
                        out_stmts[s].kind = VSS_CL_STMT_NOP;
                    }
                    break;
                }

                case VSS_MIR_STMT_ASSIGN: {
                    const VSS_MirPlace *dst = &st->as.assign.dest;
                    const VSS_MirRvalue *rv = &st->as.assign.rvalue;

                    if (dst->proj_count == 1 && dst->projections[0].kind == VSS_MIR_PROJ_DEREF &&
                        rv->kind == VSS_MIR_RVAL_USE) {
                        out_stmts[s].kind = VSS_CL_STMT_DEREF_STORE;
                        out_stmts[s].dest_local = dst->local;
                        if (!map_operand(fn, &rv->as.use, &out_stmts[s].rvalue.lhs, diags, st->line, st->col)) {
                            ok = false;
                        }
                        break;
                    }
                    if (dst->proj_count > 0) {
                        vss_type_diag_emit(diags, "E0702", st->line, st->col, NULL, NULL,
                                           "Unsupported projected assignment destination in M9 native backend.");
                        ok = false;
                        break;
                    }

                    out_stmts[s].dest_local = dst->local;
                    if (rv->kind == VSS_MIR_RVAL_USE &&
                        (rv->as.use.kind == VSS_MIR_OP_COPY || rv->as.use.kind == VSS_MIR_OP_MOVE) &&
                        rv->as.use.as.place.proj_count == 1 &&
                        rv->as.use.as.place.projections[0].kind == VSS_MIR_PROJ_DEREF) {
                        out_stmts[s].kind = VSS_CL_STMT_DEREF_LOAD;
                        out_stmts[s].rvalue.lhs.kind = VSS_CL_OP_COPY_LOCAL;
                        out_stmts[s].rvalue.lhs.ty = VSS_CL_TYPE_PTR;
                        out_stmts[s].rvalue.lhs.local = rv->as.use.as.place.local;
                        break;
                    }

                    out_stmts[s].kind = VSS_CL_STMT_ASSIGN;
                    switch (rv->kind) {
                        case VSS_MIR_RVAL_USE:
                            out_stmts[s].rvalue.kind = VSS_CL_RVAL_USE;
                            if (!map_operand(fn, &rv->as.use, &out_stmts[s].rvalue.lhs, diags, st->line, st->col)) ok = false;
                            break;
                        case VSS_MIR_RVAL_BINARY:
                            out_stmts[s].rvalue.kind = VSS_CL_RVAL_BINARY;
                            if (!map_bin_op(rv->as.binary.op, &out_stmts[s].rvalue.op)) {
                                vss_type_diag_emit(diags, "E0702", st->line, st->col, NULL, NULL,
                                                   "Unsupported MIR binary operator in M9 native backend.");
                                ok = false;
                            } else if (!map_operand(fn, &rv->as.binary.left, &out_stmts[s].rvalue.lhs, diags, st->line, st->col) ||
                                       !map_operand(fn, &rv->as.binary.right, &out_stmts[s].rvalue.rhs, diags, st->line, st->col)) {
                                ok = false;
                            }
                            break;
                        case VSS_MIR_RVAL_UNARY:
                            out_stmts[s].rvalue.kind = VSS_CL_RVAL_UNARY;
                            if (rv->as.unary.op == VSS_TOKEN_MINUS) out_stmts[s].rvalue.op = VSS_CL_UN_NEG;
                            else if (rv->as.unary.op == VSS_TOKEN_NOT) out_stmts[s].rvalue.op = VSS_CL_UN_NOT;
                            else {
                                vss_type_diag_emit(diags, "E0702", st->line, st->col, NULL, NULL,
                                                   "Unsupported MIR unary operator in M9 native backend.");
                                ok = false;
                                break;
                            }
                            if (!map_operand(fn, &rv->as.unary.operand, &out_stmts[s].rvalue.lhs, diags, st->line, st->col)) ok = false;
                            break;
                        case VSS_MIR_RVAL_CAST: {
                            VssClType tty = VSS_CL_TYPE_I64;
                            if (!map_sys_type(rv->as.cast.target_type, &tty)) {
                                vss_type_diag_emit(diags, "E0701", st->line, st->col, NULL, NULL,
                                                   "Unsupported cast target type in M9 native backend.");
                                ok = false;
                                break;
                            }
                            out_stmts[s].rvalue.kind = VSS_CL_RVAL_CAST;
                            out_stmts[s].rvalue.target_ty = tty;
                            if (!map_operand(fn, &rv->as.cast.operand, &out_stmts[s].rvalue.lhs, diags, st->line, st->col)) ok = false;
                            break;
                        }
                        case VSS_MIR_RVAL_REF:
                            if (rv->as.ref.place.proj_count > 0 || rv->as.ref.place.local >= fn->local_count) {
                                vss_type_diag_emit(diags, "E0702", st->line, st->col, NULL, NULL,
                                                   "Unsupported projected borrow in M9 native backend.");
                                ok = false;
                                break;
                            }
                            cl_locals[rv->as.ref.place.local].needs_stack_slot = 1;
                            out_stmts[s].rvalue.kind = VSS_CL_RVAL_STACK_ADDR;
                            out_stmts[s].rvalue.addr_local = rv->as.ref.place.local;
                            break;
                        case VSS_MIR_RVAL_ARRAY:
                        case VSS_MIR_RVAL_TUPLE:
                        case VSS_MIR_RVAL_STRUCT_INIT:
                        case VSS_MIR_RVAL_OPTION_SOME:
                            vss_type_diag_emit(diags, "E0702", st->line, st->col, NULL, NULL,
                                               "Unsupported aggregate MIR rvalue (kind=%d) in M9 native backend.",
                                               (int)rv->kind);
                            ok = false;
                            break;
                    }
                    break;
                }
            }
        }

        if (!ok) break;
        const VSS_MirTerminator *t = &bb->terminator;
        cl_blocks[b].term.line = t->line;
        cl_blocks[b].term.col = t->col;

        switch (t->kind) {
            case VSS_MIR_TERM_GOTO:
                cl_blocks[b].term.kind = VSS_CL_TERM_GOTO;
                cl_blocks[b].term.target_bb = t->as.goto_term.target;
                break;
            case VSS_MIR_TERM_SWITCH_BOOL:
                cl_blocks[b].term.kind = VSS_CL_TERM_SWITCH_BOOL;
                cl_blocks[b].term.target_bb = t->as.switch_bool.true_bb;
                cl_blocks[b].term.false_bb = t->as.switch_bool.false_bb;
                if (!map_operand(fn, &t->as.switch_bool.cond, &cl_blocks[b].term.cond_or_ret, diags, t->line, t->col)) ok = false;
                break;
            case VSS_MIR_TERM_CALL: {
                cl_blocks[b].term.kind = VSS_CL_TERM_CALL;
                cl_blocks[b].term.target_bb = t->as.call.next_bb;
                cl_blocks[b].term.has_dest = t->as.call.has_dest ? 1 : 0;
                cl_blocks[b].term.dest_local = t->as.call.dest.local;
                cl_blocks[b].term.arg_count = t->as.call.arg_count;
                if (t->as.call.arg_count > 0) {
                    call_arg_allocs[b] = (VssClOperand *)calloc(t->as.call.arg_count, sizeof(VssClOperand));
                    for (size_t a = 0; a < t->as.call.arg_count && ok; a++) {
                        if (!map_operand(fn, &t->as.call.args[a], &call_arg_allocs[b][a], diags, t->line, t->col)) ok = false;
                    }
                    cl_blocks[b].term.args = call_arg_allocs[b];
                }
                if (ok && t->as.call.callee && strcmp(t->as.call.callee, "__say") == 0) {
                    if (t->as.call.arg_count != 1) {
                        vss_type_diag_emit(diags, "E0702", t->line, t->col, NULL, NULL,
                                           "Unsupported '__say' arity %zu in M9 native backend.", t->as.call.arg_count);
                        ok = false;
                    } else {
                        const char *say_sym = NULL;
                        if (!ensure_say_helper(bctx, (VssClType)call_arg_allocs[b][0].ty, &say_sym, diags, t->line, t->col)) {
                            ok = false;
                        } else {
                            cl_blocks[b].term.callee = say_sym;
                        }
                    }
                } else {
                    cl_blocks[b].term.callee = t->as.call.callee;
                }
                break;
            }
            case VSS_MIR_TERM_RETURN:
                cl_blocks[b].term.kind = VSS_CL_TERM_RETURN;
                cl_blocks[b].term.has_dest = t->as.ret.has_value ? 1 : 0;
                if (t->as.ret.has_value) {
                    if (!map_operand(fn, &t->as.ret.value, &cl_blocks[b].term.cond_or_ret, diags, t->line, t->col)) ok = false;
                }
                break;
            case VSS_MIR_TERM_UNREACHABLE:
                cl_blocks[b].term.kind = VSS_CL_TERM_UNREACHABLE;
                break;
            case VSS_MIR_TERM_NONE:
                vss_type_diag_emit(diags, "E0702", t->line, t->col, NULL, NULL,
                                   "Incomplete basic block terminator (TERM_NONE) in M9 native backend.");
                ok = false;
                break;
        }
    }

    if (ok) {
        VssClFunction cl_fn = {
            fn->name,
            ret_ty,
            cl_locals,
            fn->local_count,
            cl_blocks,
            fn->block_count,
            fn->entry_bb
        };
        char *err = NULL;
        if (!vss_cl_compile_function(bctx->cl, &cl_fn, &err)) {
            emit_bridge_err(diags, "E0703", fn->line, fn->col, err);
            ok = false;
        }
    }

    for (size_t b = 0; b < fn->block_count; b++) {
        free((void *)cl_blocks[b].stmts);
        free(call_arg_allocs[b]);
    }
    free(call_arg_allocs);
    free(cl_blocks);
    free(cl_locals);
    return ok;
}

static bool cl_backend_emit_object(void *raw_ctx,
                                   const char *output_path,
                                   VSS_TypeDiagList *diags) {
    CraneliftBackendCtx *bctx = (CraneliftBackendCtx *)raw_ctx;
    char *err = NULL;
    if (!vss_cl_emit_object(bctx->cl, output_path, &err)) {
        emit_bridge_err(diags, "E0704", 0, 0, err);
        return false;
    }
    return true;
}

static void cl_backend_destroy(void *raw_ctx) {
    CraneliftBackendCtx *bctx = (CraneliftBackendCtx *)raw_ctx;
    if (!bctx) return;
    vss_cl_context_destroy(bctx->cl);
    free(bctx);
}

static const VSS_CodegenBackend g_cranelift_backend = {
    "cranelift",
    cl_backend_init,
    cl_backend_declare_global,
    cl_backend_declare_function,
    cl_backend_compile_function,
    cl_backend_emit_object,
    cl_backend_destroy
};

/* ---- Public Backend Registry & Pipeline ---- */

bool vss_backend_init(void) { return true; }
void vss_backend_shutdown(void) {}

const char *vss_backend_cranelift_version(void) {
    return vss_cl_version();
}

void vss_backend_detect_host_target(VSS_TargetConfig *out_cfg) {
    memset(out_cfg, 0, sizeof(*out_cfg));
#if defined(_WIN32)
    out_cfg->os = VSS_OS_WINDOWS;
    out_cfg->arch = VSS_ARCH_X86_64;
    out_cfg->pointer_size = 8;
    out_cfg->is_pic = false;
    snprintf(out_cfg->triple, sizeof(out_cfg->triple), "x86_64-pc-windows-msvc");
#elif defined(__APPLE__)
    out_cfg->os = VSS_OS_MACOS;
#if defined(__aarch64__) || defined(__arm64__)
    out_cfg->arch = VSS_ARCH_AARCH64;
    snprintf(out_cfg->triple, sizeof(out_cfg->triple), "aarch64-apple-darwin");
#else
    out_cfg->arch = VSS_ARCH_X86_64;
    snprintf(out_cfg->triple, sizeof(out_cfg->triple), "x86_64-apple-darwin");
#endif
    out_cfg->pointer_size = 8;
    out_cfg->is_pic = true;
#else
    out_cfg->os = VSS_OS_LINUX;
    out_cfg->arch = VSS_ARCH_X86_64;
    out_cfg->pointer_size = 8;
    out_cfg->is_pic = true;
    snprintf(out_cfg->triple, sizeof(out_cfg->triple), "x86_64-unknown-linux-gnu");
#endif
}

bool vss_backend_parse_target(const char *target_str,
                              VSS_TargetConfig *out_cfg,
                              VSS_TypeDiagList *diags) {
    if (!target_str || strcmp(target_str, "host") == 0) {
        vss_backend_detect_host_target(out_cfg);
        return true;
    }
    memset(out_cfg, 0, sizeof(*out_cfg));
    out_cfg->pointer_size = 8;

    const char *triple = target_str;
    if (strcmp(target_str, "win-x64") == 0 || strcmp(target_str, "windows-x64") == 0) {
        triple = "x86_64-pc-windows-msvc";
    } else if (strcmp(target_str, "linux-x64") == 0) {
        triple = "x86_64-unknown-linux-gnu";
    } else if (strcmp(target_str, "macos-x64") == 0) {
        triple = "x86_64-apple-darwin";
    } else if (strcmp(target_str, "macos-arm64") == 0) {
        triple = "aarch64-apple-darwin";
    }

    if (!vss_cl_is_target_supported(triple)) {
        vss_type_diag_emit(diags, "E0705", 0, 0, NULL, NULL,
                           "Unsupported native compilation target '%s'.", target_str);
        return false;
    }

    snprintf(out_cfg->triple, sizeof(out_cfg->triple), "%s", triple);
    out_cfg->arch = (strncmp(triple, "aarch64", 7) == 0) ? VSS_ARCH_AARCH64 : VSS_ARCH_X86_64;
    if (strstr(triple, "windows")) {
        out_cfg->os = VSS_OS_WINDOWS;
        out_cfg->is_pic = false;
    } else if (strstr(triple, "apple") || strstr(triple, "darwin")) {
        out_cfg->os = VSS_OS_MACOS;
        out_cfg->is_pic = true;
    } else {
        out_cfg->os = VSS_OS_LINUX;
        out_cfg->is_pic = true;
    }
    return true;
}

const VSS_CodegenBackend *vss_backend_get(const char *name) {
    if (!name || strcmp(name, "cranelift") == 0) {
        return &g_cranelift_backend;
    }
    return NULL;
}

bool vss_backend_compile_program(const VSS_MirProgram *prog,
                                 VSS_SysTypeChecker *tc,
                                 const VSS_BackendCompileOptions *opts) {
    if (!prog || !tc || !opts || !opts->output_path) return false;

    const VSS_CodegenBackend *be = vss_backend_get(opts->backend_name);
    if (!be) {
        vss_type_diag_emit(&tc->diags, "E0705", 0, 0, NULL, NULL,
                           "Unknown native backend '%s'. Supported: cranelift.",
                           opts->backend_name ? opts->backend_name : "(null)");
        return false;
    }

    if (!opts->overwrite) {
        FILE *chk = fopen(opts->output_path, "rb");
        if (chk) {
            fclose(chk);
            vss_type_diag_emit(&tc->diags, "E0704", 0, 0, NULL, NULL,
                               "Output object '%s' already exists; pass --force to overwrite.",
                               opts->output_path);
            return false;
        }
    }

    void *ctx = NULL;
    if (!be->init(&opts->target, "vss_module", &ctx, &tc->diags)) {
        return false;
    }

    bool ok = true;
    /* Pass 1: Declare all functions in the module so mutual/forward calls resolve. */
    for (size_t i = 0; i < prog->func_count && ok; i++) {
        const VSS_MirFunction *fn = prog->functions[i];
        size_t param_count = 0;
        for (size_t l = 0; l < fn->local_count; l++) {
            if (fn->locals[l].is_param) param_count++;
        }
        const VSS_SysType **ptypes = param_count > 0
                                         ? (const VSS_SysType **)calloc(param_count, sizeof(const VSS_SysType *))
                                         : NULL;
        size_t pi = 0;
        for (size_t l = 0; l < fn->local_count; l++) {
            if (fn->locals[l].is_param) ptypes[pi++] = fn->locals[l].type;
        }
        VSS_BackendFuncSig sig = { fn->name, ptypes, param_count, fn->return_type, false };
        if (!be->declare_function(ctx, &sig, &tc->diags)) ok = false;
        free((void *)ptypes);
    }

    /* Pass 2: Compile every MIR function. */
    for (size_t i = 0; i < prog->func_count && ok; i++) {
        if (opts->verbose) {
            fprintf(stderr, "[%s] compiling function '%s' (%zu blocks, %zu locals)\n",
                    be->name, prog->functions[i]->name,
                    prog->functions[i]->block_count, prog->functions[i]->local_count);
        }
        if (!be->compile_function(ctx, prog->functions[i], &tc->diags)) ok = false;
    }

    if (ok) {
        if (!be->emit_object(ctx, opts->output_path, &tc->diags)) {
            remove(opts->output_path);
            ok = false;
        }
    }

    be->destroy(ctx);
    return ok;
}
