#include "codegen/statements/statements.h"
#include "ast/kinds.h"
#include "ast/types.h"
#include "codegen/debug_info/debug.h"
#include "codegen/defers/defers.h"
#include "codegen/expressions/expressions.h"
#include "codegen/types.h"
#include "codegen/types/types.h"
#include "ids.h"
#include "utils/macros.h"
#include "utils/types.h"

#include <assert.h>
#include <llvm-c/Core.h>
#include <llvm-c/Target.h>
#include <llvm-c/Types.h>

// ====== Returns ======
static bool codegen_return_statement(CodegenCtx *ctx, const AstNode *node);

// ====== Variable Declaration =======
static bool codegen_variable_declaration(CodegenCtx *ctx, const AstNode *node);

// ====== If Statements =======
static BlockResult codegen_if_statement(CodegenCtx *ctx, const AstNode *node);

// ====== While Loop =======
static bool codegen_while_loop(CodegenCtx *ctx, const AstNode *node);

// ====== For Loop =======
static bool codegen_for_loop(CodegenCtx *ctx, const AstNode *node);

/* 
 *
 * ==================================
 *
 *          Block entrypoint
 *
 * ==================================
 * 
 */

BlockResult codegen_block(CodegenCtx *ctx, const AstNode *node) {
    assert(node->kind == AST_BLOCK);

    LLVMMetadataRef llvm_debug_scope = debug_context_enter_scope(ctx->debug_ctx, node->tokens.start);

    defer_context_enter(ctx);

    for (u32 i = 0; i < node->as.block.statements.count; i += 1) {
        const AstNodeId statement_id  = node->as.block.statements.ids[i];
        const AstNode *statement_node = &ctx->file->ast.nodes[statement_id];

        debug_context_create_statement(ctx, statement_node);

        switch (statement_node->kind) {
        case AST_NO_OP: {
            continue;
        }

        case AST_BLOCK: {
            BlockResult result = codegen_block(ctx, statement_node);

            if (result == BLOCK_ERROR || result == BLOCK_TERMINATED) {
                return result;
            }

            break;
        }

        case AST_VARIABLE_DECL: {
            if (!codegen_variable_declaration(ctx, statement_node)) {
                return BLOCK_ERROR;
            }

            break;
        }

        case AST_IF_STMT: {
            BlockResult result = codegen_if_statement(ctx, statement_node);

            if (result == BLOCK_ERROR || result == BLOCK_TERMINATED) {
                return result;
            }

            break;
        }

        case AST_FOR_LOOP: {
            if (!codegen_for_loop(ctx, statement_node)) {
                return BLOCK_ERROR;
            }

            break;
        }

        case AST_WHILE_LOOP: {
            if (!codegen_while_loop(ctx, statement_node)) {
                return BLOCK_ERROR;
            }

            break;
        }

        case AST_BREAK_STMT: {
            if (!defer_context_emit_stacks_until_stack(ctx, ctx->control_flow_defer_stack)) {
                return BLOCK_ERROR;
            }

            LLVMBuildBr(ctx->llvm_builder, ctx->control_flow_merge);
            defer_context_exit(ctx);

            debug_context_exit_scope(ctx->debug_ctx, llvm_debug_scope);

            return BLOCK_TERMINATED;
        }

        case AST_CONTINUE_STMT: {
            if (!defer_context_emit_stacks_until_stack(ctx, ctx->control_flow_defer_stack)) {
                return BLOCK_ERROR;
            }

            LLVMBuildBr(ctx->llvm_builder, ctx->control_flow_condition);
            defer_context_exit(ctx);

            debug_context_exit_scope(ctx->debug_ctx, llvm_debug_scope);

            return BLOCK_TERMINATED;
        }

        case AST_UNARY_OP:
        case AST_BINARY_OP:
        case AST_FUNCTION_CALL: {
            if (!codegen_expression(ctx, statement_node)) {
                return BLOCK_ERROR;
            }

            break;
        }

        case AST_DEFER_STMT: {
            defer_context_append(ctx, statement_node->as.defer_stmt.expr);

            break;
        }

        case AST_RETURN_STMT: {
            if (codegen_return_statement(ctx, statement_node)) {
                defer_context_exit(ctx);

                debug_context_exit_scope(ctx->debug_ctx, llvm_debug_scope);

                return BLOCK_TERMINATED;
            }

            return BLOCK_ERROR;
        }

        default:
            UNREACHABLE("Impossible statement %s", AST_KIND_STRINGS[statement_node->kind]);
        }
    }

    if (!defer_context_emit_current_stack(ctx)) {
        return BLOCK_ERROR;
    }

    defer_context_exit(ctx);

    debug_context_exit_scope(ctx->debug_ctx, llvm_debug_scope);

    return BLOCK_NOT_TERMINATED;
}

/* 
 *
 * ==================================
 *
 *          Return statement
 *
 * ==================================
 * 
 */

static bool codegen_return_statement(CodegenCtx *ctx, const AstNode *node) {
    assert(node->kind == AST_RETURN_STMT);

    // ================ Emit deferred statments ===================
    if (!defer_context_emit_all_stacks(ctx)) {
        return false;
    }

    // ================ emit llvm.va_end ==================

    if (ctx->llvm_ap_address != null) {
        const u32 intrinsic_id = LLVMLookupIntrinsicID("llvm.va_end", sizeof("llvm.va_end") - 1);
        assert(intrinsic_id != 0);

        LLVMTypeRef va_end_overload_types[] = {LLVMPointerTypeInContext(ctx->llvm_ctx, 0)};
        LLVMValueRef va_end_fn              = LLVMGetIntrinsicDeclaration(
            ctx->llvm_module,
            intrinsic_id,
            va_end_overload_types,
            1
        );

        LLVMTypeRef param_types[] = {LLVMPointerTypeInContext(ctx->llvm_ctx, 0)};
        LLVMTypeRef va_end_type   = LLVMFunctionType(LLVMVoidTypeInContext(ctx->llvm_ctx), param_types, 1, 0);

        LLVMValueRef args[] = {ctx->llvm_ap_address};

        LLVMBuildCall2(ctx->llvm_builder, va_end_type, va_end_fn, args, 1, "");
    }

    // ================ Actual return ===================

    if (node->as.return_stmt.expr == AST_NODE_ID_NONE) {
        LLVMBuildRetVoid(ctx->llvm_builder);
        return true;
    }

    const AstNode *expression = &ctx->file->ast.nodes[node->as.return_stmt.expr];

    LLVMValueRef value = codegen_expression(ctx, expression);

    LLVMBuildRet(ctx->llvm_builder, value);

    return true;
}

/* 
 *
 * ==================================
 *
 *        Variable Declaration
 *
 * ==================================
 * 
 */

static bool codegen_variable_declaration(CodegenCtx *ctx, const AstNode *node) {
    assert(node->kind == AST_VARIABLE_DECL);

    LLVMTypeRef type = type_to_llvm_type(node->resolved_type_id);

    u32 alignment = LLVMABIAlignmentOfType(ctx->llvm_data_target, type);
    u32 abi_size  = LLVMABISizeOfType(ctx->llvm_data_target, type);

    if (node->flags & AST_FLAG_FOREIGN) {
        str8 str = ctx->ws->global_string_interner.entries[node->as.variable_decl.name].str;

        LLVMValueRef foreign_variable = LLVMAddGlobal(ctx->llvm_module, type, "");
        LLVMSetValueName2(foreign_variable, str.ptr, str.len);
        LLVMSetLinkage(foreign_variable, LLVMExternalLinkage);

        ctx->symbol_map[node->resolved_symbol_id] = foreign_variable;

        return true;
    }

    // Move builder to the declarations block
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, ctx->declarations_block);

    LLVMValueRef address = LLVMBuildAlloca(ctx->llvm_builder, type, "");
    LLVMSetAlignment(address, alignment);

    ctx->symbol_map[node->resolved_symbol_id] = address;

    // Reposition builder back to the function block
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, ctx->current_block);

    if (node->as.variable_decl.init_expr != AST_NODE_ID_NONE) {
        const AstNodeId expression_id  = node->as.variable_decl.init_expr;
        const AstNode *expression_node = &ctx->file->ast.nodes[expression_id];

        LLVMValueRef value = codegen_expression(ctx, expression_node);

        if (value == null) {
            return false;
        }

        if (abi_size >= 128) {
            LLVMTypeRef i64_type = type_to_llvm_type(ctx->ws->builtin_types.type_i64);

            LLVMValueRef size = LLVMConstInt(i64_type, abi_size, 0);

            return LLVMBuildMemMove(ctx->llvm_builder, address, alignment, value, alignment, size);
        } else {
            LLVMBuildStore(ctx->llvm_builder, value, address);
        }
    } else {
        if (abi_size >= 128) {
            LLVMTypeRef i8_type  = type_to_llvm_type(ctx->ws->builtin_types.type_i8);
            LLVMTypeRef i64_type = type_to_llvm_type(ctx->ws->builtin_types.type_i64);

            LLVMValueRef zero = LLVMConstInt(i8_type, 0, 0);
            LLVMValueRef size = LLVMConstInt(i64_type, abi_size, 0);

            LLVMBuildMemSet(ctx->llvm_builder, address, zero, size, alignment);
        } else {
            LLVMValueRef zero_initializer = LLVMConstNull(type);

            if (zero_initializer == null) {
                return false;
            }

            LLVMBuildStore(ctx->llvm_builder, zero_initializer, address);
        }
    }

    debug_context_create_variable(ctx, node, address, alignment);

    return true;
}

/* 
 *
 * =============================
 *
 *        If Statements
 *
 * =============================
 * 
 */

static BlockResult codegen_if_statement(CodegenCtx *ctx, const AstNode *node) {
    assert(node->kind == AST_IF_STMT);

    // ==== initialization ====
    const AstNodeId else_id  = node->as.if_stmt.else_block;
    const AstNode *else_node = else_id != AST_NODE_ID_NONE ? &ctx->file->ast.nodes[else_id] : null;

    u32 branch_count = node->as.if_stmt.branches.count;

    LLVMBasicBlockRef merge_block = null;

    // ==== each branch ====
    for (u32 i = 0; i < branch_count; i += 1) {
        const AstNodeId branch_id  = node->as.if_stmt.branches.ids[i];
        const AstNode *branch_node = &ctx->file->ast.nodes[branch_id];

        const AstNodeId condition_id  = branch_node->as.branch.condition;
        const AstNode *condition_node = &ctx->file->ast.nodes[condition_id];

        const AstNodeId body_id  = branch_node->as.branch.body;
        const AstNode *body_node = &ctx->file->ast.nodes[body_id];

        // Create branch's body
        LLVMBasicBlockRef body_block = LLVMAppendBasicBlockInContext(ctx->llvm_ctx, ctx->current_function, "if.body");

        // ==== branch condition ====
        LLVMValueRef condition = codegen_expression(ctx, condition_node);

        if (!condition) {
            return BLOCK_ERROR;
        }

        // ==== next branch if false, else goto body ====
        LLVMBasicBlockRef next_branch_block = null;

        if (i + 1 < branch_count) {
            next_branch_block = LLVMCreateBasicBlockInContext(ctx->llvm_ctx, "if.cond");
        } else if (else_node != null) {
            next_branch_block = LLVMCreateBasicBlockInContext(ctx->llvm_ctx, "if.else");
        } else {
            merge_block = !merge_block
                              ? LLVMCreateBasicBlockInContext(ctx->llvm_ctx, "if.merge")
                              : merge_block;

            next_branch_block = merge_block;
        }

        LLVMBuildCondBr(ctx->llvm_builder, condition, body_block, next_branch_block);

        // ==== branch body ====
        LLVMPositionBuilderAtEnd(ctx->llvm_builder, body_block);
        ctx->current_block = body_block;

        BlockResult body_result = codegen_block(ctx, body_node);

        if (body_result == BLOCK_ERROR) {
            return BLOCK_ERROR;
        }

        if (body_result == BLOCK_NOT_TERMINATED) {
            merge_block = !merge_block
                              ? LLVMCreateBasicBlockInContext(ctx->llvm_ctx, "if.merge")
                              : merge_block;

            LLVMBuildBr(ctx->llvm_builder, merge_block);
        }

        if (next_branch_block != merge_block) {
            LLVMAppendExistingBasicBlock(ctx->current_function, next_branch_block);

            LLVMPositionBuilderAtEnd(ctx->llvm_builder, next_branch_block);
            ctx->current_block = next_branch_block;
        }
    }

    // ==== else block ====
    if (else_node != null) {
        BlockResult body_result = codegen_block(ctx, else_node);

        if (body_result == BLOCK_ERROR) {
            return BLOCK_ERROR;
        }

        if (body_result == BLOCK_NOT_TERMINATED) {
            merge_block = !merge_block
                              ? LLVMCreateBasicBlockInContext(ctx->llvm_ctx, "if.merge")
                              : merge_block;

            LLVMBuildBr(ctx->llvm_builder, merge_block);
        }
    }

    if (!merge_block) {
        return BLOCK_TERMINATED;
    }

    LLVMAppendExistingBasicBlock(ctx->current_function, merge_block);
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, merge_block);
    ctx->current_block = merge_block;

    return BLOCK_NOT_TERMINATED;
}

/* 
 *
 * =============================
 *
 *        While Loops
 *
 * =============================
 * 
 */

static bool codegen_while_loop(CodegenCtx *ctx, const AstNode *node) {
    assert(node->kind == AST_WHILE_LOOP);

    // ==== blocks ====
    LLVMBasicBlockRef cond_block  = LLVMAppendBasicBlockInContext(ctx->llvm_ctx, ctx->current_function, "while.cond");
    LLVMBasicBlockRef body_block  = LLVMAppendBasicBlockInContext(ctx->llvm_ctx, ctx->current_function, "while.body");
    LLVMBasicBlockRef merge_block = LLVMAppendBasicBlockInContext(ctx->llvm_ctx, ctx->current_function, "while.merge");

    // ==== cfg blocks ====
    LLVMBasicBlockRef previous_control_flow_condition_block = ctx->control_flow_condition;
    LLVMBasicBlockRef previous_control_flow_merge_block     = ctx->control_flow_merge;

    ctx->control_flow_condition = cond_block;
    ctx->control_flow_merge     = merge_block;

    LLVMBuildBr(ctx->llvm_builder, cond_block);

    // ==== condition ====
    const AstNodeId condition_id  = node->as.while_loop.condition;
    const AstNode *condition_node = &ctx->file->ast.nodes[condition_id];

    LLVMPositionBuilderAtEnd(ctx->llvm_builder, cond_block);
    ctx->current_block = cond_block;

    LLVMValueRef condition = codegen_expression(ctx, condition_node);

    if (!condition) {
        return false;
    }

    LLVMBuildCondBr(ctx->llvm_builder, condition, body_block, merge_block);

    // ==== body ====
    const AstNodeId body_id  = node->as.while_loop.body;
    const AstNode *body_node = &ctx->file->ast.nodes[body_id];

    LLVMPositionBuilderAtEnd(ctx->llvm_builder, body_block);
    ctx->current_block = body_block;

    // Redundant defer stack for deferring inside of the loop for `continue` and `break`!
    ctx->control_flow_defer_stack = defer_context_enter(ctx);

    BlockResult body_result = codegen_block(ctx, body_node);

    // Every enter needs an exit;
    defer_context_exit(ctx);

    if (body_result == BLOCK_ERROR) {
        return false;
    }

    if (body_result == BLOCK_NOT_TERMINATED) {
        LLVMBuildBr(ctx->llvm_builder, cond_block);
    }

    // ==== merge ====
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, merge_block);
    ctx->current_block = merge_block;

    ctx->control_flow_condition = previous_control_flow_condition_block;
    ctx->control_flow_merge     = previous_control_flow_merge_block;

    return true;
}

/* 
 *
 * =============================
 *
 *           For Loops
 *
 * =============================
 * 
 */

static bool codegen_for_loop(CodegenCtx *ctx, const AstNode *node) {
    assert(node->kind == AST_FOR_LOOP);

    AstNode *init_node = &ctx->file->ast.nodes[node->as.for_loop.init];
    AstNode *cond_node = &ctx->file->ast.nodes[node->as.for_loop.cond];
    AstNode *step_node = &ctx->file->ast.nodes[node->as.for_loop.step];
    AstNode *body_node = &ctx->file->ast.nodes[node->as.for_loop.body];

    // ==== blocks ====
    LLVMBasicBlockRef init_block  = LLVMAppendBasicBlockInContext(ctx->llvm_ctx, ctx->current_function, "for.init");
    LLVMBasicBlockRef cond_block  = LLVMAppendBasicBlockInContext(ctx->llvm_ctx, ctx->current_function, "for.cond");
    LLVMBasicBlockRef step_block  = LLVMAppendBasicBlockInContext(ctx->llvm_ctx, ctx->current_function, "for.step");
    LLVMBasicBlockRef body_block  = LLVMAppendBasicBlockInContext(ctx->llvm_ctx, ctx->current_function, "for.body");
    LLVMBasicBlockRef merge_block = LLVMAppendBasicBlockInContext(ctx->llvm_ctx, ctx->current_function, "for.merge");

    // ==== cfg blocks ====
    LLVMBasicBlockRef previous_control_flow_condition_block = ctx->control_flow_condition;
    LLVMBasicBlockRef previous_control_flow_merge_block     = ctx->control_flow_merge;

    ctx->control_flow_condition = step_block;
    ctx->control_flow_merge     = merge_block;

    // ==== initializer ====
    LLVMBuildBr(ctx->llvm_builder, init_block);
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, init_block);

    ctx->current_block = init_block;

    if (!codegen_variable_declaration(ctx, init_node)) {
        return false;
    }

    // ==== condition ====
    LLVMBuildBr(ctx->llvm_builder, cond_block);
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, cond_block);

    ctx->current_block = cond_block;

    LLVMValueRef condition = codegen_expression(ctx, cond_node);

    if (!condition) {
        return false;
    }

    LLVMBuildCondBr(ctx->llvm_builder, condition, body_block, merge_block);

    // ==== step ====
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, step_block);

    ctx->current_block = step_block;

    LLVMValueRef step = codegen_expression(ctx, step_node);

    if (!step) {
        return null;
    }

    LLVMBuildBr(ctx->llvm_builder, cond_block);

    // ==== body ====
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, body_block);

    ctx->current_block = body_block;

    // Redundant defer stack for deferring inside of the loop for `continue` and `break`!
    ctx->control_flow_defer_stack = defer_context_enter(ctx);

    BlockResult body_result = codegen_block(ctx, body_node);

    // Every enter needs an exit;
    defer_context_exit(ctx);

    if (body_result == BLOCK_ERROR) {
        return false;
    }

    if (body_result == BLOCK_NOT_TERMINATED) {
        LLVMBuildBr(ctx->llvm_builder, step_block);
    }

    // ==== merge ====
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, merge_block);

    ctx->current_block = merge_block;

    ctx->control_flow_condition = previous_control_flow_condition_block;
    ctx->control_flow_merge     = previous_control_flow_merge_block;

    return true;
}
