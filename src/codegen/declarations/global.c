#include "ast/kinds.h"
#include "ast/types.h"
#include "codegen/declarations/declarations.h"
#include "codegen/expressions/expressions.h"
#include "codegen/types/types.h"
#include "ids.h"

#include <assert.h>
#include <llvm-c/Core.h>
#include <llvm-c/Types.h>
#include <stdio.h>

LLVMValueRef codegen_global_variable(CodegenCtx *ctx, AstNode *node) {
    assert(node->kind == AST_VARIABLE_DECL);

    str8 name = ctx->ws->global_string_interner.entries[node->as.variable_decl.name].str;

    LLVMTypeRef type = type_to_llvm_type(node->resolved_type_id);

    LLVMValueRef variable = LLVMAddGlobal(ctx->llvm_module, type, "");
    LLVMSetValueName2(variable, name.ptr, name.len);

    LLVMValueRef value = LLVMConstNull(type);

    if (node->as.variable_decl.init_expr != AST_NODE_ID_NONE) {
        AstNodeId value_id  = node->as.variable_decl.init_expr;
        AstNode *value_node = &ctx->file->ast.nodes[value_id];

        value = codegen_expression(ctx, value_node);

        if (!value) {
            return null;
        }

        LLVMSetInitializer(variable, value);
    }

    if (node->as.variable_decl.alignment_directive != AST_NODE_ID_NONE) {
        AstNode *alignment_node = &ctx->file->ast.nodes[node->as.variable_decl.alignment_directive];
        assert(alignment_node->kind == AST_LITERAL);

        u32 alignment = alignment_node->as.literal.as.integer;

        LLVMSetAlignment(variable, alignment);
    }

    if (node->flags & AST_FLAG_FOREIGN) {
        LLVMSetLinkage(variable, LLVMExternalLinkage);
    }

    if (node->flags & AST_FLAG_CONSTANT) {
        LLVMSetGlobalConstant(variable, true);
    }

    ctx->symbol_map[node->resolved_symbol_id] = variable;

    if (node->resolved_symbol_id == ctx->ws->type_table_id) {
        LLVMValueRef type_table = codegen_type_table(ctx);

        LLVMSetInitializer(variable, type_table);
    }

    return variable;
}
