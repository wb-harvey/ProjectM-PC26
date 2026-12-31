#ifndef HLSL_GENERATOR_H
#define HLSL_GENERATOR_H

#include "CodeWriter.h"
#include "HLSLTree.h"

#include <set>
#include <string>

namespace M4
{

/**
 * Writes the syntax tree as a Direct3D 11 pixel shader (shader model 5).
 *
 * The parser accepts the language of Direct3D 9, with more extensions than Microsoft's compiler has. The result
 * calculates like shader model 3 where shader model 5 would return "not a number" instead, see also GLSLGenerator.
 *
 * - Uniforms keep their names. Everything else gets a prefix, so names can't be reserved words.
 * - A sampler "s" becomes the texture "s" with the sampler state "s_state".
 */
class HLSLGenerator
{
public:
    enum Flags
    {
        Flag_NoGradients = 1 << 0, // Only read the largest mipmap, for textures used in loops which can't be unrolled.
    };

    HLSLGenerator();

    bool Generate(HLSLTree* tree, const char* entryName, unsigned int flags = 0);
    const char* GetResult() const;

private:
    void CollectNames();
    std::string GetName(const char* name) const;

    void OutputHelperFunctions();
    void OutputEntryCaller(const HLSLFunction* entryFunction);

    void OutputStatements(int indent, HLSLStatement* statement, const HLSLType* returnType = NULL);
    void OutputFunction(int indent, HLSLFunction* function);
    void OutputArguments(const HLSLArgument* argument);
    void OutputDeclaration(HLSLDeclaration* declaration, bool isGlobal);
    void OutputHiddenVariables(int indent, HLSLDeclaration* declaration);
    void OutputDeclarationBody(const HLSLType& type, const char* name);
    void OutputInitialValue(HLSLDeclaration* declaration);
    void OutputZero(const HLSLType& type);
    void OutputArraySize(const HLSLType& type);

    void OutputExpression(HLSLExpression* expression, const HLSLType* dstType = NULL);
    void OutputExpressionWithoutCast(HLSLExpression* expression);
    void OutputUnaryExpression(HLSLUnaryExpression* expression);
    void OutputBinaryExpression(HLSLBinaryExpression* expression);
    void OutputMultiplication(HLSLExpression* factor1, HLSLExpression* factor2, const HLSLType& type);
    void OutputDivision(HLSLExpression* dividend, HLSLExpression* divisor, const HLSLType& type);
    void OutputConstructor(HLSLConstructorExpression* expression);
    void OutputFunctionCall(HLSLFunctionCall* functionCall);
    void OutputTextureRead(HLSLFunctionCall* functionCall);
    void OutputPower(HLSLExpression* base, HLSLExpression* exponent, const HLSLType& type);
    void OutputArgumentList(HLSLExpression* expression, const HLSLArgument* argument);

    bool IsNonZeroConstant(HLSLExpression* expression);

    void Error(const char* format, ...);

private:
    CodeWriter                       m_writer;
    HLSLTree*                        m_tree;
    unsigned int                     m_flags;
    bool                             m_error;
    std::string                      m_prefix;
    std::set<std::string>            m_uniformNames;
    std::set<std::string>            m_hiddenVariables; // Variables used in the initial value of a new one with the same name.
    bool                             m_isInitialValue;
    std::set<const HLSLFunction*>    m_functions; // Functions defined in the shader, all others are built in.
};

}

#endif
