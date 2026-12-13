use std::collections::HashMap;
use std::ffi::{CStr, CString};
use std::fs::File;
use std::io::Write;
use std::os::raw::c_char;
use std::ptr;
use std::str::FromStr;

use cranelift_codegen::ir::condcodes::{FloatCC, IntCC};
use cranelift_codegen::ir::{
    types, AbiParam, Block, InstBuilder, MemFlagsData, Signature, StackSlot, StackSlotData,
    StackSlotKind, TrapCode, Type, Value,
};
use cranelift_codegen::isa;
use cranelift_codegen::settings::{self, Configurable};
use cranelift_codegen::Context;
use cranelift_frontend::{FunctionBuilder, FunctionBuilderContext, Variable};
use cranelift_module::{DataDescription, DataId, FuncId, Linkage, Module};
use cranelift_object::{ObjectBuilder, ObjectModule};
use target_lexicon::Triple;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct VssClOperand {
    pub kind: u32,
    pub ty: u32,
    pub local: u32,
    pub bool_val: u8,
    pub int_val: i64,
    pub float_val: f64,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct VssClRvalue {
    pub kind: u32,
    pub op: u32,
    pub target_ty: u32,
    pub addr_local: u32,
    pub lhs: VssClOperand,
    pub rhs: VssClOperand,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct VssClStmt {
    pub kind: u32,
    pub dest_local: u32,
    pub line: i32,
    pub col: i32,
    pub rvalue: VssClRvalue,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct VssClTerm {
    pub kind: u32,
    pub target_bb: u32,
    pub false_bb: u32,
    pub dest_local: u32,
    pub has_dest: u8,
    pub line: i32,
    pub col: i32,
    pub callee: *const c_char,
    pub args: *const VssClOperand,
    pub arg_count: usize,
    pub cond_or_ret: VssClOperand,
}

#[repr(C)]
pub struct VssClBlock {
    pub id: u32,
    pub stmts: *const VssClStmt,
    pub stmt_count: usize,
    pub term: VssClTerm,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct VssClLocal {
    pub id: u32,
    pub ty: u32,
    pub is_param: u8,
    pub needs_stack_slot: u8,
}

#[repr(C)]
pub struct VssClFunction {
    pub name: *const c_char,
    pub return_ty: u32,
    pub locals: *const VssClLocal,
    pub local_count: usize,
    pub blocks: *const VssClBlock,
    pub block_count: usize,
    pub entry_bb: u32,
}

#[repr(C)]
pub struct VssClFuncDecl {
    pub name: *const c_char,
    pub param_tys: *const u32,
    pub param_count: usize,
    pub return_ty: u32,
    pub is_external: u8,
}

#[repr(C)]
pub struct VssClGlobalDecl {
    pub name: *const c_char,
    pub size: usize,
    pub align: usize,
    pub is_mut: u8,
}

pub struct VssClContext {
    module: Option<ObjectModule>,
    codegen_ctx: Context,
    builder_ctx: FunctionBuilderContext,
    funcs: HashMap<String, (FuncId, Signature)>,
    globals: HashMap<String, DataId>,
    ptr_type: Type,
}

const VERSION_STR: &[u8] = b"cranelift-0.138.1\0";

fn set_err(out_err: *mut *mut c_char, msg: &str) {
    if out_err.is_null() {
        return;
    }
    let clean = msg.replace('\0', " ");
    if let Ok(cs) = CString::new(clean) {
        unsafe {
            *out_err = cs.into_raw();
        }
    }
}

unsafe fn cstr_to_str<'a>(p: *const c_char) -> Result<&'a str, String> {
    if p.is_null() {
        return Err("null string pointer across C ABI".to_string());
    }
    CStr::from_ptr(p)
        .to_str()
        .map_err(|e| format!("invalid UTF-8 string: {e}"))
}

fn map_type(ty: u32, ptr_type: Type) -> Result<Option<Type>, String> {
    match ty {
        0 => Ok(None),            // UNIT
        1 => Ok(Some(types::I8)), // BOOL
        2 | 6 => Ok(Some(types::I8)),
        3 | 7 => Ok(Some(types::I16)),
        4 | 8 => Ok(Some(types::I32)),
        5 | 9 => Ok(Some(types::I64)),
        10 => Ok(Some(types::F32)),
        11 => Ok(Some(types::F64)),
        12 => Ok(Some(ptr_type)),
        _ => Err(format!("unsupported VssClType id {ty}")),
    }
}

fn is_unsigned(ty: u32) -> bool {
    matches!(ty, 6 | 7 | 8 | 9)
}

fn is_float(ty: u32) -> bool {
    matches!(ty, 10 | 11)
}

fn load_local(
    idx: usize,
    builder: &mut FunctionBuilder,
    vars: &[Option<Variable>],
    slots: &[Option<(StackSlot, Type)>],
    ptr_type: Type,
) -> Result<Value, String> {
    if let Some((slot, cl_ty)) = slots.get(idx).and_then(|s| *s) {
        return Ok(builder.ins().stack_load(ptr_type, cl_ty, slot, 0));
    }
    let var = vars
        .get(idx)
        .and_then(|v| *v)
        .ok_or_else(|| format!("operand references unmapped local _{idx}"))?;
    Ok(builder.use_var(var))
}

fn store_local(
    idx: usize,
    val: Value,
    builder: &mut FunctionBuilder,
    vars: &[Option<Variable>],
    slots: &[Option<(StackSlot, Type)>],
    expected_tys: &[Option<Type>],
    ptr_type: Type,
) -> Result<(), String> {
    if let Some(Some(exp_ty)) = expected_tys.get(idx) {
        let got_ty = builder.func.dfg.value_type(val);
        if got_ty != *exp_ty {
            return Err(format!(
                "type mismatch storing into local _{idx}: expected {exp_ty}, got {got_ty}"
            ));
        }
    }
    if let Some((slot, _)) = slots.get(idx).and_then(|s| *s) {
        builder.ins().stack_store(ptr_type, val, slot, 0);
    }
    if let Some(var) = vars.get(idx).and_then(|v| *v) {
        builder.def_var(var, val);
    }
    Ok(())
}

fn lower_operand(
    op: &VssClOperand,
    builder: &mut FunctionBuilder,
    vars: &[Option<Variable>],
    slots: &[Option<(StackSlot, Type)>],
    ptr_type: Type,
) -> Result<Option<Value>, String> {
    match op.kind {
        0 => Ok(None), // CONST_UNIT
        1 => Ok(Some(builder.ins().iconst(types::I8, if op.bool_val != 0 { 1 } else { 0 }))),
        2 => {
            let cl_ty = map_type(op.ty, ptr_type)?
                .ok_or_else(|| "integer constant cannot have Unit type".to_string())?;
            Ok(Some(builder.ins().iconst(cl_ty, op.int_val)))
        }
        3 => match op.ty {
            10 => Ok(Some(builder.ins().f32const(op.float_val as f32))),
            11 => Ok(Some(builder.ins().f64const(op.float_val))),
            _ => Err(format!("invalid float constant type {}", op.ty)),
        },
        4 | 5 => Ok(Some(load_local(op.local as usize, builder, vars, slots, ptr_type)?)),
        other => Err(format!("unsupported VssClOperandKind {other}")),
    }
}

fn lower_binary(
    bin_op: u32,
    lhs_ty: u32,
    lhs: Value,
    rhs: Value,
    builder: &mut FunctionBuilder,
) -> Result<Value, String> {
    if is_float(lhs_ty) {
        return match bin_op {
            0 => Ok(builder.ins().fadd(lhs, rhs)),
            1 => Ok(builder.ins().fsub(lhs, rhs)),
            2 => Ok(builder.ins().fmul(lhs, rhs)),
            3 => Ok(builder.ins().fdiv(lhs, rhs)),
            5 => Ok(builder.ins().fcmp(FloatCC::Equal, lhs, rhs)),
            6 => Ok(builder.ins().fcmp(FloatCC::NotEqual, lhs, rhs)),
            7 => Ok(builder.ins().fcmp(FloatCC::LessThan, lhs, rhs)),
            8 => Ok(builder.ins().fcmp(FloatCC::LessThanOrEqual, lhs, rhs)),
            9 => Ok(builder.ins().fcmp(FloatCC::GreaterThan, lhs, rhs)),
            10 => Ok(builder.ins().fcmp(FloatCC::GreaterThanOrEqual, lhs, rhs)),
            _ => Err(format!("unsupported float binary op {bin_op}")),
        };
    }

    let unsigned = is_unsigned(lhs_ty);
    match bin_op {
        0 => Ok(builder.ins().iadd(lhs, rhs)),
        1 => Ok(builder.ins().isub(lhs, rhs)),
        2 => Ok(builder.ins().imul(lhs, rhs)),
        3 => {
            builder.ins().trapz(rhs, TrapCode::INTEGER_DIVISION_BY_ZERO);
            if unsigned {
                Ok(builder.ins().udiv(lhs, rhs))
            } else {
                Ok(builder.ins().sdiv(lhs, rhs))
            }
        }
        4 => {
            builder.ins().trapz(rhs, TrapCode::INTEGER_DIVISION_BY_ZERO);
            if unsigned {
                Ok(builder.ins().urem(lhs, rhs))
            } else {
                Ok(builder.ins().srem(lhs, rhs))
            }
        }
        5 => Ok(builder.ins().icmp(IntCC::Equal, lhs, rhs)),
        6 => Ok(builder.ins().icmp(IntCC::NotEqual, lhs, rhs)),
        7 => Ok(builder.ins().icmp(
            if unsigned { IntCC::UnsignedLessThan } else { IntCC::SignedLessThan },
            lhs,
            rhs,
        )),
        8 => Ok(builder.ins().icmp(
            if unsigned { IntCC::UnsignedLessThanOrEqual } else { IntCC::SignedLessThanOrEqual },
            lhs,
            rhs,
        )),
        9 => Ok(builder.ins().icmp(
            if unsigned { IntCC::UnsignedGreaterThan } else { IntCC::SignedGreaterThan },
            lhs,
            rhs,
        )),
        10 => Ok(builder.ins().icmp(
            if unsigned { IntCC::UnsignedGreaterThanOrEqual } else { IntCC::SignedGreaterThanOrEqual },
            lhs,
            rhs,
        )),
        11 => Ok(builder.ins().band(lhs, rhs)),
        12 => Ok(builder.ins().bor(lhs, rhs)),
        other => Err(format!("unsupported integer/bool binary op {other}")),
    }
}

fn lower_cast(
    src_ty: u32,
    dst_ty: u32,
    val: Value,
    builder: &mut FunctionBuilder,
    ptr_type: Type,
) -> Result<Value, String> {
    if src_ty == dst_ty {
        return Ok(val);
    }
    let dst_cl = map_type(dst_ty, ptr_type)?
        .ok_or_else(|| "cannot cast to Unit type".to_string())?;
    let src_cl = map_type(src_ty, ptr_type)?
        .ok_or_else(|| "cannot cast from Unit type".to_string())?;

    if !is_float(src_ty) && !is_float(dst_ty) {
        let src_bits = src_cl.bits();
        let dst_bits = dst_cl.bits();
        if src_bits == dst_bits {
            return Ok(val);
        } else if dst_bits > src_bits {
            if is_unsigned(src_ty) || src_ty == 1 {
                return Ok(builder.ins().uextend(dst_cl, val));
            } else {
                return Ok(builder.ins().sextend(dst_cl, val));
            }
        } else {
            return Ok(builder.ins().ireduce(dst_cl, val));
        }
    }

    if !is_float(src_ty) && is_float(dst_ty) {
        if is_unsigned(src_ty) {
            return Ok(builder.ins().fcvt_from_uint(dst_cl, val));
        } else {
            return Ok(builder.ins().fcvt_from_sint(dst_cl, val));
        }
    }

    if is_float(src_ty) && !is_float(dst_ty) {
        if is_unsigned(dst_ty) {
            return Ok(builder.ins().fcvt_to_uint_sat(dst_cl, val));
        } else {
            return Ok(builder.ins().fcvt_to_sint_sat(dst_cl, val));
        }
    }

    // Float to float
    if src_cl.bits() < dst_cl.bits() {
        Ok(builder.ins().fpromote(dst_cl, val))
    } else {
        Ok(builder.ins().fdemote(dst_cl, val))
    }
}

#[no_mangle]
pub extern "C" fn vss_cl_version() -> *const c_char {
    VERSION_STR.as_ptr() as *const c_char
}

#[no_mangle]
pub extern "C" fn vss_cl_is_target_supported(target_triple: *const c_char) -> u8 {
    let Ok(tstr) = (unsafe { cstr_to_str(target_triple) }) else {
        return 0;
    };
    let Ok(triple) = Triple::from_str(tstr) else {
        return 0;
    };
    if isa::lookup(triple).is_ok() {
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn vss_cl_context_create(
    target_triple: *const c_char,
    module_name: *const c_char,
    is_pic: u8,
    out_err: *mut *mut c_char,
) -> *mut VssClContext {
    let tstr = match unsafe { cstr_to_str(target_triple) } {
        Ok(s) => s,
        Err(e) => {
            set_err(out_err, &e);
            return ptr::null_mut();
        }
    };
    let mname = match unsafe { cstr_to_str(module_name) } {
        Ok(s) => s,
        Err(e) => {
            set_err(out_err, &e);
            return ptr::null_mut();
        }
    };

    let triple = match Triple::from_str(tstr) {
        Ok(t) => t,
        Err(e) => {
            set_err(out_err, &format!("invalid target triple '{tstr}': {e}"));
            return ptr::null_mut();
        }
    };

    let mut flag_builder = settings::builder();
    if is_pic != 0 {
        let _ = flag_builder.set("is_pic", "true");
    }
    let _ = flag_builder.set("opt_level", "none");

    let isa_builder = match isa::lookup(triple) {
        Ok(b) => b,
        Err(e) => {
            set_err(out_err, &format!("unsupported target '{tstr}': {e}"));
            return ptr::null_mut();
        }
    };

    let isa = match isa_builder.finish(settings::Flags::new(flag_builder)) {
        Ok(i) => i,
        Err(e) => {
            set_err(out_err, &format!("ISA initialization failed: {e}"));
            return ptr::null_mut();
        }
    };

    let ptr_type = isa.pointer_type();
    let obj_builder = match ObjectBuilder::new(isa, mname, cranelift_module::default_libcall_names()) {
        Ok(b) => b,
        Err(e) => {
            set_err(out_err, &format!("ObjectBuilder failed: {e}"));
            return ptr::null_mut();
        }
    };

    let module = ObjectModule::new(obj_builder);
    let codegen_ctx = module.make_context();

    Box::into_raw(Box::new(VssClContext {
        module: Some(module),
        codegen_ctx,
        builder_ctx: FunctionBuilderContext::new(),
        funcs: HashMap::new(),
        globals: HashMap::new(),
        ptr_type,
    }))
}

#[no_mangle]
pub extern "C" fn vss_cl_context_destroy(ctx: *mut VssClContext) {
    if !ctx.is_null() {
        unsafe {
            drop(Box::from_raw(ctx));
        }
    }
}

#[no_mangle]
pub extern "C" fn vss_cl_declare_global(
    ctx: *mut VssClContext,
    decl: *const VssClGlobalDecl,
    out_err: *mut *mut c_char,
) -> u8 {
    if ctx.is_null() || decl.is_null() {
        set_err(out_err, "null pointer passed to vss_cl_declare_global");
        return 0;
    }
    let ctx = unsafe { &mut *ctx };
    let decl = unsafe { &*decl };
    let Some(module) = ctx.module.as_mut() else {
        set_err(out_err, "module already finalized");
        return 0;
    };
    let name = match unsafe { cstr_to_str(decl.name) } {
        Ok(s) => s,
        Err(e) => {
            set_err(out_err, &e);
            return 0;
        }
    };
    let data_id = match module.declare_data(name, Linkage::Export, decl.is_mut != 0, false) {
        Ok(id) => id,
        Err(e) => {
            set_err(out_err, &format!("declare_data '{name}' failed: {e}"));
            return 0;
        }
    };
    let mut desc = DataDescription::new();
    desc.define_zeroinit(decl.size.max(1));
    if decl.align > 0 {
        desc.set_align(decl.align as u64);
    }
    if let Err(e) = module.define_data(data_id, &desc) {
        set_err(out_err, &format!("define_data '{name}' failed: {e}"));
        return 0;
    }
    ctx.globals.insert(name.to_string(), data_id);
    1
}

#[no_mangle]
pub extern "C" fn vss_cl_declare_function(
    ctx: *mut VssClContext,
    decl: *const VssClFuncDecl,
    out_err: *mut *mut c_char,
) -> u8 {
    if ctx.is_null() || decl.is_null() {
        set_err(out_err, "null pointer passed to vss_cl_declare_function");
        return 0;
    }
    let ctx = unsafe { &mut *ctx };
    let decl = unsafe { &*decl };
    let Some(module) = ctx.module.as_mut() else {
        set_err(out_err, "module already finalized");
        return 0;
    };
    let name = match unsafe { cstr_to_str(decl.name) } {
        Ok(s) => s,
        Err(e) => {
            set_err(out_err, &e);
            return 0;
        }
    };
    if ctx.funcs.contains_key(name) {
        return 1;
    }

    let mut sig = module.make_signature();
    let param_tys = if decl.param_count > 0 && !decl.param_tys.is_null() {
        unsafe { std::slice::from_raw_parts(decl.param_tys, decl.param_count) }
    } else {
        &[]
    };
    for &pt in param_tys {
        match map_type(pt, ctx.ptr_type) {
            Ok(Some(cl_t)) => sig.params.push(AbiParam::new(cl_t)),
            Ok(None) => {} // Unit param omitted
            Err(e) => {
                set_err(out_err, &format!("function '{name}' param: {e}"));
                return 0;
            }
        }
    }
    match map_type(decl.return_ty, ctx.ptr_type) {
        Ok(Some(cl_r)) => sig.returns.push(AbiParam::new(cl_r)),
        Ok(None) => {}
        Err(e) => {
            set_err(out_err, &format!("function '{name}' return: {e}"));
            return 0;
        }
    }

    let linkage = if decl.is_external != 0 {
        Linkage::Import
    } else {
        Linkage::Export
    };
    let func_id = match module.declare_function(name, linkage, &sig) {
        Ok(id) => id,
        Err(e) => {
            set_err(out_err, &format!("declare_function '{name}' failed: {e}"));
            return 0;
        }
    };
    ctx.funcs.insert(name.to_string(), (func_id, sig));
    1
}

#[no_mangle]
pub extern "C" fn vss_cl_compile_function(
    ctx: *mut VssClContext,
    fn_desc: *const VssClFunction,
    out_err: *mut *mut c_char,
) -> u8 {
    if ctx.is_null() || fn_desc.is_null() {
        set_err(out_err, "null pointer passed to vss_cl_compile_function");
        return 0;
    }
    let ctx = unsafe { &mut *ctx };
    let fn_desc = unsafe { &*fn_desc };

    let name = match unsafe { cstr_to_str(fn_desc.name) } {
        Ok(s) => s.to_string(),
        Err(e) => {
            set_err(out_err, &e);
            return 0;
        }
    };

    let Some((func_id, sig)) = ctx.funcs.get(&name).cloned() else {
        set_err(out_err, &format!("function '{name}' not declared before compilation"));
        return 0;
    };
    let Some(module) = ctx.module.as_mut() else {
        set_err(out_err, "module already finalized");
        return 0;
    };

    ctx.codegen_ctx.func.signature = sig;
    let locals = if fn_desc.local_count > 0 && !fn_desc.locals.is_null() {
        unsafe { std::slice::from_raw_parts(fn_desc.locals, fn_desc.local_count) }
    } else {
        &[]
    };
    let blocks = if fn_desc.block_count > 0 && !fn_desc.blocks.is_null() {
        unsafe { std::slice::from_raw_parts(fn_desc.blocks, fn_desc.block_count) }
    } else {
        &[]
    };
    if blocks.is_empty() {
        set_err(out_err, &format!("function '{name}' has 0 basic blocks"));
        return 0;
    }

    let ptr_type = ctx.ptr_type;
    let frontend_config = module.isa().frontend_config();
    let res: Result<(), String> = (|| {
        let entry_idx = fn_desc.entry_bb as usize;
        if entry_idx >= blocks.len() {
            return Err(format!("invalid entry_bb {} in '{name}'", fn_desc.entry_bb));
        }

        // Compute reachable blocks from entry_idx so dead join blocks with empty returns
        // do not trigger Cranelift IR verifier errors.
        let mut reachable = vec![false; blocks.len()];
        let mut stack = vec![entry_idx];
        while let Some(bi) = stack.pop() {
            if bi >= blocks.len() || reachable[bi] {
                continue;
            }
            reachable[bi] = true;
            let t = &blocks[bi].term;
            match t.kind {
                0 | 2 => stack.push(t.target_bb as usize), // GOTO / CALL
                1 => {
                    stack.push(t.target_bb as usize);
                    stack.push(t.false_bb as usize);
                }
                _ => {}
            }
        }

        let mut builder = FunctionBuilder::new(&mut ctx.codegen_ctx.func, &mut ctx.builder_ctx);

        let mut cl_blocks: Vec<Option<Block>> = vec![None; blocks.len()];
        for (i, &is_reach) in reachable.iter().enumerate() {
            if is_reach {
                cl_blocks[i] = Some(builder.create_block());
            }
        }
        let entry_cl_bb = cl_blocks[entry_idx].unwrap();
        builder.append_block_params_for_function_params(entry_cl_bb);

        let mut vars: Vec<Option<Variable>> = vec![None; locals.len()];
        let mut slots: Vec<Option<(StackSlot, Type)>> = vec![None; locals.len()];
        let mut expected_tys: Vec<Option<Type>> = vec![None; locals.len()];
        let mut param_slot_idx = 0usize;

        for (i, loc) in locals.iter().enumerate() {
            if let Some(cl_ty) = map_type(loc.ty, ptr_type)? {
                let var = builder.declare_var(cl_ty);
                vars[i] = Some(var);
                expected_tys[i] = Some(cl_ty);
                if loc.needs_stack_slot != 0 {
                    let sz = cl_ty.bytes();
                    let slot = builder.create_sized_stack_slot(StackSlotData::new(
                        StackSlotKind::ExplicitSlot,
                        sz,
                        0,
                    ));
                    slots[i] = Some((slot, cl_ty));
                }
            }
        }

        // Bind entry block parameters to parameter locals.
        builder.switch_to_block(entry_cl_bb);
        for (i, loc) in locals.iter().enumerate() {
            if loc.is_param != 0 {
                if vars[i].is_some() {
                    let pval = builder.block_params(entry_cl_bb)[param_slot_idx];
                    param_slot_idx += 1;
                    store_local(i, pval, &mut builder, &vars, &slots, &expected_tys, ptr_type)?;
                }
            }
        }

        for (bidx, bb) in blocks.iter().enumerate() {
            let Some(cur_cl_bb) = cl_blocks[bidx] else {
                continue;
            };
            if bidx != entry_idx {
                builder.switch_to_block(cur_cl_bb);
            }
            let stmts = if bb.stmt_count > 0 && !bb.stmts.is_null() {
                unsafe { std::slice::from_raw_parts(bb.stmts, bb.stmt_count) }
            } else {
                &[]
            };

            for st in stmts {
                match st.kind {
                    1 => {} // NOP
                    0 => {
                        // ASSIGN
                        let val_opt: Option<Value> = match st.rvalue.kind {
                            0 => lower_operand(&st.rvalue.lhs, &mut builder, &vars, &slots, ptr_type)?,
                            1 => {
                                let l = lower_operand(&st.rvalue.lhs, &mut builder, &vars, &slots, ptr_type)?
                                    .ok_or_else(|| "binary lhs cannot be Unit".to_string())?;
                                let r = lower_operand(&st.rvalue.rhs, &mut builder, &vars, &slots, ptr_type)?
                                    .ok_or_else(|| "binary rhs cannot be Unit".to_string())?;
                                Some(lower_binary(st.rvalue.op, st.rvalue.lhs.ty, l, r, &mut builder)?)
                            }
                            2 => {
                                let v = lower_operand(&st.rvalue.lhs, &mut builder, &vars, &slots, ptr_type)?
                                    .ok_or_else(|| "unary operand cannot be Unit".to_string())?;
                                match st.rvalue.op {
                                    0 => {
                                        if is_float(st.rvalue.lhs.ty) {
                                            Some(builder.ins().fneg(v))
                                        } else {
                                            Some(builder.ins().ineg(v))
                                        }
                                    }
                                    1 => {
                                        let one = builder.ins().iconst(types::I8, 1);
                                        Some(builder.ins().bxor(v, one))
                                    }
                                    other => return Err(format!("unsupported unary op {other}")),
                                }
                            }
                            3 => {
                                let v = lower_operand(&st.rvalue.lhs, &mut builder, &vars, &slots, ptr_type)?
                                    .ok_or_else(|| "cast operand cannot be Unit".to_string())?;
                                Some(lower_cast(
                                    st.rvalue.lhs.ty,
                                    st.rvalue.target_ty,
                                    v,
                                    &mut builder,
                                    ptr_type,
                                )?)
                            }
                            4 => {
                                // STACK_ADDR
                                let target_loc = st.rvalue.addr_local as usize;
                                let (slot, _) = slots
                                    .get(target_loc)
                                    .and_then(|s| *s)
                                    .ok_or_else(|| format!("missing stack slot for local _{target_loc}"))?;
                                Some(builder.ins().stack_addr(ptr_type, slot, 0))
                            }
                            other => return Err(format!("unsupported rvalue kind {other}")),
                        };

                        let dst = st.dest_local as usize;
                        if let Some(val) = val_opt {
                            store_local(dst, val, &mut builder, &vars, &slots, &expected_tys, ptr_type)?;
                        }
                    }
                    2 => {
                        // DEREF_STORE: *ptr_local = rvalue.lhs
                        let addr = load_local(st.dest_local as usize, &mut builder, &vars, &slots, ptr_type)?;
                        if let Some(val) = lower_operand(&st.rvalue.lhs, &mut builder, &vars, &slots, ptr_type)? {
                            builder.ins().store(MemFlagsData::trusted(), val, addr, 0);
                        }
                    }
                    3 => {
                        // DEREF_LOAD: dst = *ptr_local (rvalue.lhs is ptr operand)
                        let ptr_val = lower_operand(&st.rvalue.lhs, &mut builder, &vars, &slots, ptr_type)?
                            .ok_or_else(|| "deref load address cannot be Unit".to_string())?;
                        let dst = st.dest_local as usize;
                        if vars.get(dst).and_then(|v| *v).is_some() {
                            let load_ty = map_type(locals[dst].ty, ptr_type)?
                                .ok_or_else(|| "deref load dest cannot be Unit".to_string())?;
                            let loaded = builder.ins().load(load_ty, MemFlagsData::trusted(), ptr_val, 0);
                            store_local(dst, loaded, &mut builder, &vars, &slots, &expected_tys, ptr_type)?;
                        }
                    }
                    other => return Err(format!("unsupported statement kind {other}")),
                }
            }

            let term = &bb.term;
            match term.kind {
                0 => {
                    // GOTO
                    let tgt = cl_blocks
                        .get(term.target_bb as usize)
                        .and_then(|b| *b)
                        .ok_or_else(|| format!("invalid goto target bb{}", term.target_bb))?;
                    builder.ins().jump(tgt, &[]);
                }
                1 => {
                    // SWITCH_BOOL
                    let cond = lower_operand(&term.cond_or_ret, &mut builder, &vars, &slots, ptr_type)?
                        .ok_or_else(|| "switch_bool condition cannot be Unit".to_string())?;
                    let tbb = cl_blocks
                        .get(term.target_bb as usize)
                        .and_then(|b| *b)
                        .ok_or_else(|| format!("invalid true_bb bb{}", term.target_bb))?;
                    let fbb = cl_blocks
                        .get(term.false_bb as usize)
                        .and_then(|b| *b)
                        .ok_or_else(|| format!("invalid false_bb bb{}", term.false_bb))?;
                    builder.ins().brif(cond, tbb, &[], fbb, &[]);
                }
                2 => {
                    // CALL
                    let callee_name = unsafe { cstr_to_str(term.callee) }?;
                    let (callee_id, _) = ctx
                        .funcs
                        .get(callee_name)
                        .cloned()
                        .ok_or_else(|| format!("undeclared callee '{callee_name}'"))?;
                    let callee_ref = module.declare_func_in_func(callee_id, builder.func);
                    let args_slice = if term.arg_count > 0 && !term.args.is_null() {
                        unsafe { std::slice::from_raw_parts(term.args, term.arg_count) }
                    } else {
                        &[]
                    };
                    let mut arg_vals = Vec::with_capacity(args_slice.len());
                    for a in args_slice {
                        if let Some(av) = lower_operand(a, &mut builder, &vars, &slots, ptr_type)? {
                            arg_vals.push(av);
                        }
                    }
                    let call_inst = builder.ins().call(callee_ref, &arg_vals);
                    if term.has_dest != 0 {
                        let results = builder.inst_results(call_inst);
                        if let Some(&r0) = results.first() {
                            store_local(term.dest_local as usize, r0, &mut builder, &vars, &slots, &expected_tys, ptr_type)?;
                        }
                    }
                    let next_bb = cl_blocks
                        .get(term.target_bb as usize)
                        .and_then(|b| *b)
                        .ok_or_else(|| format!("invalid call next_bb bb{}", term.target_bb))?;
                    builder.ins().jump(next_bb, &[]);
                }
                3 => {
                    // RETURN
                    if term.has_dest != 0 {
                        if let Some(rv) = lower_operand(&term.cond_or_ret, &mut builder, &vars, &slots, ptr_type)? {
                            builder.ins().return_(&[rv]);
                        } else {
                            builder.ins().return_(&[]);
                        }
                    } else if fn_desc.return_ty != 0 {
                        if vars.first().and_then(|v| *v).is_some() {
                            let rv = load_local(0, &mut builder, &vars, &slots, ptr_type)?;
                            builder.ins().return_(&[rv]);
                        } else {
                            return Err(format!("missing return value in '{name}'"));
                        }
                    } else {
                        builder.ins().return_(&[]);
                    }
                }
                4 => {
                    // UNREACHABLE
                    builder.ins().trap(TrapCode::user(1).unwrap());
                }
                other => return Err(format!("unsupported terminator kind {other}")),
            }
        }

        builder.seal_all_blocks();
        builder.finalize(frontend_config);
        Ok(())
    })();

    if let Err(e) = res {
        ctx.codegen_ctx.clear();
        set_err(out_err, &e);
        return 0;
    }

    if let Err(e) = module.define_function(func_id, &mut ctx.codegen_ctx) {
        ctx.codegen_ctx.clear();
        set_err(out_err, &format!("define_function '{name}' failed: {e}"));
        return 0;
    }
    ctx.codegen_ctx.clear();
    1
}

#[no_mangle]
pub extern "C" fn vss_cl_emit_object(
    ctx: *mut VssClContext,
    output_path: *const c_char,
    out_err: *mut *mut c_char,
) -> u8 {
    if ctx.is_null() {
        set_err(out_err, "null context passed to vss_cl_emit_object");
        return 0;
    }
    let ctx = unsafe { &mut *ctx };
    let path = match unsafe { cstr_to_str(output_path) } {
        Ok(s) => s,
        Err(e) => {
            set_err(out_err, &e);
            return 0;
        }
    };
    let Some(module) = ctx.module.take() else {
        set_err(out_err, "object already emitted for this context");
        return 0;
    };
    let product = module.finish();
    let bytes = match product.emit() {
        Ok(b) => b,
        Err(e) => {
            set_err(out_err, &format!("object emit failed: {e}"));
            return 0;
        }
    };
    match File::create(path).and_then(|mut f| f.write_all(&bytes)) {
        Ok(()) => 1,
        Err(e) => {
            set_err(out_err, &format!("failed to write object file '{path}': {e}"));
            0
        }
    }
}

#[no_mangle]
pub extern "C" fn vss_cl_free_string(s: *mut c_char) {
    if !s.is_null() {
        unsafe {
            drop(CString::from_raw(s));
        }
    }
}
