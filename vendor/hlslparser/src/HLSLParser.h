//=============================================================================
//
// Render/HLSLParser.h
//
// Created by Max McGuire (max@unknownworlds.com)
// Copyright (c) 2013, Unknown Worlds Entertainment, Inc.
//
//=============================================================================

#ifndef HLSL_PARSER_H
#define HLSL_PARSER_H

//#include "Engine/StringPool.h"
//#include "Engine/Array.h"
#include "Engine.h"

#include "HLSLTokenizer.h"
#include "HLSLTree.h"
#include <string>

namespace M4
{

struct EffectState;

class HLSLParser
{

public:

    HLSLParser(Allocator* allocator, HLSLTree *tree);

    bool Parse(const char *fileName, const char *buffer, size_t length);
    bool ApplyPreprocessor(const char* fileName, const char* buffer, size_t length, std::string & sourcePreprocessed);

private:

    bool Accept(int token);
    bool Expect(int token);

    /**
     * Special form of Accept for accepting a word that is not actually a token
     * but will be treated like one. This is useful for HLSL keywords that are
     * only tokens in specific contexts (like in/inout in parameter lists).
     */
    bool Accept(const char* token);
    bool Expect(const char* token);

    bool AcceptIdentifier(const char*& identifier);
    bool ExpectIdentifier(const char*& identifier);
    bool AcceptFloat(float& value);
    bool AcceptInt(int& value);
    bool AcceptType(bool allowVoid, HLSLType& type);
    bool ExpectType(bool allowVoid, HLSLType& type);
    bool AcceptBinaryOperator(int priority, HLSLBinaryOp& binaryOp);
    bool AcceptUnaryOperator(bool pre, HLSLUnaryOp& unaryOp);
    bool AcceptAssign(HLSLBinaryOp& binaryOp);
    bool AcceptTypeModifier(int & typeFlags);
    bool AcceptInterpolationModifier(int& flags);
    bool NextIsIdentifier();

    /**
     * Handles a declaration like: "float2 name[5]". If allowUnsizedArray is true, it is
     * is acceptable for the declaration to not specify the bounds of the array (i.e. name[]).
     */
    bool AcceptDeclaration(bool allowUnsizedArray, HLSLType& type, const char*& name);
    bool ExpectDeclaration(bool allowUnsizedArray, HLSLType& type, const char*& name);

    bool ParseTopLevel(HLSLStatement*& statement);
    bool ParseBlock(HLSLStatement*& firstStatement, const HLSLType& returnType);
    bool ParseStatementOrBlock(HLSLStatement*& firstStatement, const HLSLType& returnType, bool scoped = true);
    bool ParseStatement(HLSLStatement*& statement, const HLSLType& returnType);
    bool ParseDeclaration(HLSLDeclaration*& declaration);
    bool ParseFieldDeclaration(HLSLStructField*& field);
    //bool ParseBufferFieldDeclaration(HLSLBufferField*& field);
    bool ParseExpression(HLSLExpression*& expression);
    bool ParseExpressionSequence(HLSLExpression*& expression);
    bool ParseBinaryExpression(int priority, HLSLExpression*& expression);
    bool ParseBinaryOperators(int priority, HLSLExpression*& expression);
    bool ParseTerminalExpression(HLSLExpression*& expression);
    bool ParsePostfixOperators(HLSLExpression*& expression);
    bool ParseExpressionList(int endToken, bool allowEmptyEnd, HLSLExpression*& firstExpression, int& numExpressions);
    bool ParseArrayValues(HLSLExpression*& firstExpression, HLSLExpression*& lastExpression);
    bool ParseArgumentList(HLSLArgument*& firstArgument, int& numArguments, int& numOutputArguments);
    bool ParseDeclarationAssignment(HLSLDeclaration* declaration);
    bool ParsePartialConstructor(HLSLExpression*& expression, const HLSLType& type);

    bool ParseStateName(bool isSamplerState, bool isPipelineState, const char*& name, const EffectState *& state);
    bool ParseColorMask(int& mask);
    bool ParseStateValue(const EffectState * state, HLSLStateAssignment* stateAssignment);
    bool ParseStateAssignment(HLSLStateAssignment*& stateAssignment, bool isSamplerState, bool isPipelineState);
    bool ParseSamplerState(HLSLExpression*& expression);
    bool ParseTechnique(HLSLStatement*& statement);
    bool ParsePass(HLSLPass*& pass);
    bool ParsePipeline(HLSLStatement*& pipeline);
    bool ParseStage(HLSLStatement*& stage);
    bool ParsePreprocessorDefine();
    bool ProcessConditionals(const std::string& source, std::string& result);

    bool ParseAttributeList(HLSLAttribute*& attribute);
    bool ParseAttributeBlock(HLSLAttribute*& attribute);

    bool CheckForUnexpectedEndOfStream(int endToken);

    const HLSLStruct* FindUserDefinedType(const char* name) const;

    void BeginScope();
    void EndScope();

    /** Returns the name of a variable in the translated code, and keeps it alive if its loop has already ended. */
    const char* UseVariable(const char* name);

    /** Gives the variables of a loop another name in the translated code if they hide an existing variable. */
    void RenameLoopVariables(HLSLDeclaration* declarations, int firstVariable);

    void DeclareVariable(const char* name, const HLSLType& type);

    /** Returned pointer is only valid until Declare or Begin/EndScope is called. */
    const HLSLType* FindVariable(const char* name, bool& global) const;

    const HLSLFunction* FindFunction(const char* name) const;
    const HLSLFunction* FindFunction(const HLSLFunction* fun) const;

    bool GetIsFunction(const char* name) const;
    
    /** Finds the overloaded function that matches the specified call. */
    const HLSLFunction* MatchFunctionCall(const HLSLFunctionCall* functionCall, const char* name);

    /** Gets the type of the named field on the specified object type (fieldName can also specify a swizzle. ) */
    bool GetMemberType(const HLSLType& objectType, HLSLMemberAccess * memberAccess);

    /** Finds the overload of a built-in function which only uses the components all arguments have, and shortens the arguments. */
    const HLSLFunction* ShortenArguments(HLSLFunctionCall* functionCall, const HLSLFunction* function);

    /** Wraps an expression in a cast to the given type. Keeps its place in a list of expressions. */
    HLSLExpression* AddCast(HLSLExpression* expression, HLSLBaseType type);

    /** Only keeps the first component of a calculation with a float1. */
    HLSLExpression* KeepFirstComponent(HLSLExpression* expression);

    bool CheckTypeCast(const HLSLType& srcType, const HLSLType& dstType);

    const char* GetFileName();
    int GetLineNumber() const;

    bool ProcessMacroArguments(HLSLMacro* macro, std::string & sourcePreprocessed);
    HLSLMacro *ProcessMacroFromIdentifier(std::string & sourcePreprocessed, bool &addOriginalSource);

    /** Reports an error if the macros expand to an unreasonable amount of code. */
    bool CheckMacroSize(size_t size);

private:

    /**
     * Counts how deep statements and expressions are nested while they are parsed. The parser, and all code working with
     * the resulting tree, use recursion. Without a limit, a damaged shader could use up the whole stack.
     */
    class Nesting
    {
    public:
        explicit Nesting(HLSLParser& parser);
        ~Nesting();
        Nesting(const Nesting&) = delete;
        Nesting& operator=(const Nesting&) = delete;

        /** Reports an error and returns true if the limit is exceeded. */
        bool IsTooDeep();

    private:
        HLSLParser& m_parser;
        int         m_outerHeight;
    };

    /** Adds a level to the tree of the current expression. Reports an error and returns false if it gets too high. */
    bool AddLevel();

    static const int s_maxNesting = 250;
    static const int s_maxHeight = 500;
    static const int s_maxRepeatedTargets = 4; // In the target of one assignment.
    static const int s_maxMacroNesting = 100;
    static const size_t s_maxMacroSize = 4 * 1024 * 1024;

    struct Variable
    {
        const char*     name;
        HLSLType        type;
        const char*     outputName;     // Name in the translated code, different if a loop variable hides another variable.
        HLSLForStatement* loop;         // Set for the variable of a loop, which can still be used after the loop.
    };

    HLSLTokenizer           m_tokenizer;
    Array<HLSLStruct*>      m_userTypes;
    Array<Variable>         m_variables;
    Array<HLSLFunction*>    m_functions;
    Array<HLSLMacro*>       m_macros;
    int                     m_numGlobals;
    int                     m_numRenamedVariables = 0;
    int                     m_numRepeatedTargets = 0;  // Number of assignments so far with a target which is written twice in GLSL.
    int                     m_nesting = 0;             // Number of nested statements and expressions being parsed.
    int                     m_height = 0;              // Height of the highest tree in the current expression.
    int                     m_macroNesting = 0;        // Number of nested macro calls being processed.
    bool                    m_macroError = false;      // Set if the macros couldn't be processed.

    HLSLTree*               m_tree;
    
    bool                    m_allowUndeclaredIdentifiers = false;
    // not used bool                    m_disableSemanticValidation = false;
};

}

#endif
