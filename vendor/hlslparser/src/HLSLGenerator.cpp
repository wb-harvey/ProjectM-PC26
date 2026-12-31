#include "HLSLGenerator.h"

#include "Engine.h"
#include "GLSLGenerator.h"

#include <cmath>
#include <cstdarg>
#include <cstring>
#include <vector>

namespace M4
{

static const HLSLType kBoolType(HLSLBaseType_Bool);
static const HLSLType kIntType(HLSLBaseType_Int);

static const char* GetTypeName(const HLSLType& type)
{
    return type.baseType == HLSLBaseType_UserDefined ? type.typeName : baseTypeDescriptions[type.baseType].typeName;
}

static bool IsNumericType(const HLSLType& type)
{
    return type.baseType >= HLSLBaseType_FirstNumeric && type.baseType <= HLSLBaseType_LastNumeric;
}

static int GetComponentCount(const HLSLType& type)
{
    return baseTypeDescriptions[type.baseType].numComponents * baseTypeDescriptions[type.baseType].height;
}

static const char* GetTextureType(const HLSLType& type)
{
    switch (type.baseType)
    {
    case HLSLBaseType_Sampler:
    case HLSLBaseType_Sampler2D:      return "Texture2D";
    case HLSLBaseType_Sampler3D:      return "Texture3D";
    case HLSLBaseType_SamplerCube:    return "TextureCube";
    case HLSLBaseType_Sampler2DArray: return "Texture2DArray";
    default:                          return NULL;
    }
}

HLSLGenerator::HLSLGenerator() :
    m_writer(/* writeFileNames= */ false)
{
    m_tree  = NULL;
    m_flags = 0;
    m_error = false;
    m_isInitialValue = false;
}

bool HLSLGenerator::Generate(HLSLTree* tree, const char* entryName, unsigned int flags)
{
    m_tree  = tree;
    m_flags = flags;
    m_error = false;
    m_writer.Reset();

    HideUnusedFunctions(m_tree, entryName);
    m_tree->ReplaceUniformsAssignments(entryName);
    CollectNames();

    const HLSLFunction* entryFunction = NULL;
    for (const HLSLFunction* function : m_functions)
    {
        if (String_Equal(function->name, entryName) && function->forward == NULL)
        {
            entryFunction = function;
        }
    }
    if (entryFunction == NULL)
    {
        Error("Entry point '%s' doesn't exist", entryName);
        return false;
    }

    OutputHelperFunctions();
    OutputStatements(0, m_tree->GetRoot()->statement);
    OutputEntryCaller(entryFunction);

    m_tree = NULL;
    return !m_error;
}

const char* HLSLGenerator::GetResult() const
{
    return m_writer.GetResult();
}

void HLSLGenerator::CollectNames()
{
    m_uniformNames.clear();
    m_functions.clear();

    for (HLSLStatement* statement = m_tree->GetRoot()->statement; statement != NULL; statement = statement->nextStatement)
    {
        if (statement->nodeType == HLSLNodeType_Function)
        {
            m_functions.insert(static_cast<HLSLFunction*>(statement));
        }
        else if (statement->nodeType == HLSLNodeType_Declaration)
        {
            HLSLDeclaration* first = static_cast<HLSLDeclaration*>(statement);
            for (HLSLDeclaration* declaration = first; declaration != NULL; declaration = declaration->nextDeclaration)
            {
                if ((first->type.flags & HLSLTypeFlag_Uniform) || IsSamplerType(declaration->type))
                {
                    m_uniformNames.insert(declaration->name);
                }
            }
        }
    }

    m_prefix = "v_";
    for (auto name = m_uniformNames.lower_bound(m_prefix); name != m_uniformNames.end() && name->compare(0, m_prefix.size(), m_prefix) == 0;
         name = m_uniformNames.lower_bound(m_prefix))
    {
        m_prefix.insert(0, "v");
    }
}

std::string HLSLGenerator::GetName(const char* name) const
{
    return m_uniformNames.count(name) != 0 ? std::string(name) : m_prefix + name;
}

void HLSLGenerator::OutputHelperFunctions()
{
    // As in GLSLGenerator, but the functions for vectors don't have to be written per component. Direct3D 9 calculates
    // "0 * infinity" and "0 / 0" as 0. All other operations can create "not a number", which then spreads.
    for (int size = 1; size <= 4; ++size)
    {
        std::string const sizeName = size > 1 ? std::to_string(size) : "";
        std::string const typeName = "float" + sizeName;
        const char* const type = typeName.c_str();

        m_writer.WriteLine(0, "%s dx_mul(%s x, %s y) { return (x == 0.0 || y == 0.0) ? 0.0 : x * y; }", type, type, type);
        m_writer.WriteLine(0, "%s dx_div(%s x, %s y) { return x == 0.0 ? 0.0 : (y == 0.0 ? x * (asint(y) < 0 ? -1.0e30 : 1.0e30) : x / (y == 0.0 ? 1.0 : y)); }", type, type, type);
        m_writer.WriteLine(0, "%s dx_divc(%s x, %s y) { return y == 0.0 ? 0.0 : x / (y == 0.0 ? 1.0 : y); }", type, type, type);
        m_writer.WriteLine(0, "%s dx_pow(%s x, %s y) { return y == 0.0 ? 1.0 : pow(abs(x), y); }", type, type, type);
        m_writer.WriteLine(0, "%s dx_pow_odd(%s x, %s y) { return x < 0.0 ? -dx_pow(x, y) : dx_pow(x, y); }", type, type, type);
        m_writer.WriteLine(0, "%s dx_pow_vec(%s x, %s y) { return y == 1.0 ? x : dx_pow(x, y); }", type, type, type);

        if (size == 1)
        {
            m_writer.WriteLine(0, "float dx_normalize(float x) { return sign(x); }");
        }
        else
        {
            m_writer.WriteLine(0, "%s dx_normalize(%s x) { float d = dot(x, x); return d == 0.0 ? 0.0 : x * rsqrt(d); }", type, type);
        }

        // Also used by %.
        m_writer.WriteLine(0, "%s dx_fmod(%s x, %s y) { %s q = x / (y == 0.0 ? 1.0 : y); %s f = frac(abs(q)) * y; return y == 0.0 ? 0.0 : (q < 0.0 ? -f : f); }",
                           type, type, type, type, type);
        if (m_tree->NeedsFunction("atan2"))
        {
            // Not a number if both are 0.
            m_writer.WriteLine(0, "%s dx_atan2(%s y, %s x) { return atan2(y, (x == 0.0 && y == 0.0) ? 1.0 : x); }", type, type, type);
        }
        if (m_tree->NeedsFunction("tanh"))
        {
            // Calculated with exp(), which gets too large.
            m_writer.WriteLine(0, "%s dx_tanh(%s x) { return tanh(clamp(x, -20.0, 20.0)); }", type, type);
        }
        if (m_tree->NeedsFunction("acos"))
        {
            m_writer.WriteLine(0, "%s dx_acos(%s x) { %s a = abs(x); %s r = sqrt(abs(1.0 - a)) * (((-0.0187293 * a + 0.0742610) * a - 0.2121144) * a + 1.5707288); return x < 0.0 ? 3.14159265 - r : r; }",
                               type, type, type, type);
        }
        if (m_tree->NeedsFunction("asin"))
        {
            m_writer.WriteLine(0, "%s dx_asin(%s x) { %s a = abs(x); %s r = sqrt(abs(1.0 - a)) * (((-0.0187293 * a + 0.0742610) * a - 0.2121144) * a + 1.5707288); return x < 0.0 ? r - 1.57079633 : 1.57079633 - r; }",
                               type, type, type, type);
        }
        if (m_tree->NeedsFunction("frexp"))
        {
            // The mantissa is above 0.5 and up to 1.
            m_writer.WriteLine(0, "%s dx_frexp(%s x, out %s e) { e = x == 0.0 ? 0.0 : ceil(log2(abs(x))); return x / exp2(e); }", type, type, type);
        }
        if (m_tree->NeedsFunction("modf"))
        {
            m_writer.WriteLine(0, "%s dx_modf(%s x, out %s e) { e = trunc(x); return x - e; }", type, type, type);
        }
        if (m_tree->NeedsFunction("sincos"))
        {
            m_writer.WriteLine(0, "void dx_sincos(%s x, out %s s, out %s c) { s = sin(x); c = cos(x); }", type, type, type);
        }

        // The outputs can have another size or type than the input: then only the first components are stored, or one value in
        // all components.
        for (int outputSize = 1; outputSize <= 4; ++outputSize)
        {
            std::string zeros;
            for (int i = size; size > 1 && i < outputSize; ++i)
            {
                zeros += ", 0";
            }
            for (const char* scalarType : {"float", "int"})
            {
                if (outputSize == size && scalarType[0] == 'f')
                {
                    // This is the function doing the calculation.
                    continue;
                }
                std::string const outputName = scalarType + (outputSize > 1 ? std::to_string(outputSize) : "");
                const char* const output = outputName.c_str();
                std::string const conversion = zeros.empty() ? "(" + outputName + ")(" : outputName + "(";
                const char* const convert = conversion.c_str();
                for (const char* function : {"frexp", "modf"})
                {
                    if (m_tree->NeedsFunction(function))
                    {
                        m_writer.WriteLine(0, "%s dx_%s(%s x, out %s o) { %s e; %s r = dx_%s(x, e); o = %se%s); return r; }", type, function, type, output,
                                           type, type, function, convert, zeros.c_str());
                    }
                }
                if (m_tree->NeedsFunction("sincos"))
                {
                    m_writer.WriteLine(0, "void dx_sincos(%s x, out %s s, out %s c) { %s vs; %s vc; dx_sincos(x, vs, vc); s = %svs%s); c = %svc%s); }", type,
                                       output, output, type, type, convert, zeros.c_str(), convert, zeros.c_str());
                }
            }
        }
    }
}

void HLSLGenerator::OutputEntryCaller(const HLSLFunction* entryFunction)
{
    if (entryFunction->returnType.baseType != HLSLBaseType_Void)
    {
        Error("The entry point can't return a value");
        return;
    }

    // All parameters have to be there, in this order, even if they aren't used: Direct3D connects the vertex shader's
    // outputs with them by position.
    std::string parameters;
    std::string arguments;
    int colors = 0;
    for (const HLSLArgument* argument = entryFunction->argument; argument != NULL; argument = argument->nextArgument)
    {
        if (argument->semantic == NULL || !IsNumericType(argument->type) || argument->type.array)
        {
            Error("The parameter '%s' of the entry point has no semantic or the wrong type", argument->name);
            return;
        }

        std::string const name = m_prefix + argument->name;
        std::string semantic = argument->semantic;
        if (argument->modifier == HLSLArgumentModifier_Out)
        {
            if (semantic.compare(0, 5, "COLOR") != 0)
            {
                Error("The output '%s' is not supported", argument->semantic);
                return;
            }
            semantic = "SV_Target" + (semantic.size() > 5 ? semantic.substr(5) : "0");
            ++colors;
        }

        parameters += std::string(parameters.empty() ? "" : ", ") + (argument->modifier == HLSLArgumentModifier_Out ? "out " : "") +
                      GetTypeName(argument->type) + " " + name + " : " + semantic;
        arguments += (arguments.empty() ? "" : ", ") + name;
    }
    if (colors == 0)
    {
        Error("The shader must output a color");
    }

    m_writer.WriteLine(0, "void main(%s) {", parameters.c_str());
    m_writer.WriteLine(1, "%s(%s);", (m_prefix + entryFunction->name).c_str(), arguments.c_str());
    m_writer.WriteLine(0, "}");
}

void HLSLGenerator::OutputStatements(int indent, HLSLStatement* statement, const HLSLType* returnType)
{
    for (; statement != NULL; statement = statement->nextStatement)
    {
        if (statement->hidden)
        {
            continue;
        }

        switch (statement->nodeType)
        {
        case HLSLNodeType_Declaration:
        {
            HLSLDeclaration* declaration = static_cast<HLSLDeclaration*>(statement);
            if (declaration->type.baseType != HLSLBaseType_Texture)
            {
                if (indent > 0)
                {
                    OutputHiddenVariables(indent, declaration);
                }
                m_writer.BeginLine(indent, declaration->fileName, declaration->line);
                OutputDeclaration(declaration, indent == 0);
                m_writer.EndLine(";");
                m_hiddenVariables.clear();
            }
            break;
        }
        case HLSLNodeType_Struct:
        {
            HLSLStruct* structure = static_cast<HLSLStruct*>(statement);
            m_writer.WriteLine(indent, "struct %s%s {", m_prefix.c_str(), structure->name);
            for (HLSLStructField* field = structure->field; field != NULL; field = field->nextField)
            {
                m_writer.BeginLine(indent + 1, field->fileName, field->line);
                m_writer.Write("%s%s ", field->type.baseType == HLSLBaseType_UserDefined ? m_prefix.c_str() : "", GetTypeName(field->type));
                m_writer.Write("%s%s", m_prefix.c_str(), field->name);
                OutputArraySize(field->type);
                m_writer.EndLine(";");
            }
            m_writer.WriteLine(indent, "};");
            break;
        }
        case HLSLNodeType_Buffer:
            Error("Constant buffers are not supported");
            break;
        case HLSLNodeType_Function:
            OutputFunction(indent, static_cast<HLSLFunction*>(statement));
            break;
        case HLSLNodeType_ExpressionStatement:
            m_writer.BeginLine(indent, statement->fileName, statement->line);
            OutputExpression(static_cast<HLSLExpressionStatement*>(statement)->expression);
            m_writer.EndLine(";");
            break;
        case HLSLNodeType_ReturnStatement:
        {
            HLSLReturnStatement* returnStatement = static_cast<HLSLReturnStatement*>(statement);
            m_writer.BeginLine(indent, statement->fileName, statement->line);
            m_writer.Write("return");
            if (returnStatement->expression != NULL)
            {
                m_writer.Write(" ");
                OutputExpression(returnStatement->expression, returnType);
            }
            m_writer.EndLine(";");
            break;
        }
        case HLSLNodeType_DiscardStatement:
            m_writer.WriteLineTagged(indent, statement->fileName, statement->line, "discard;");
            break;
        case HLSLNodeType_BreakStatement:
            m_writer.WriteLineTagged(indent, statement->fileName, statement->line, "break;");
            break;
        case HLSLNodeType_ContinueStatement:
            m_writer.WriteLineTagged(indent, statement->fileName, statement->line, "continue;");
            break;
        case HLSLNodeType_IfStatement:
        {
            HLSLIfStatement* ifStatement = static_cast<HLSLIfStatement*>(statement);
            m_writer.BeginLine(indent, statement->fileName, statement->line);
            m_writer.Write("if (");
            OutputExpression(ifStatement->condition, &kBoolType);
            m_writer.EndLine(") {");
            OutputStatements(indent + 1, ifStatement->statement, returnType);
            m_writer.WriteLine(indent, "}");
            if (ifStatement->elseStatement != NULL)
            {
                m_writer.WriteLine(indent, "else {");
                OutputStatements(indent + 1, ifStatement->elseStatement, returnType);
                m_writer.WriteLine(indent, "}");
            }
            break;
        }
        case HLSLNodeType_ForStatement:
        {
            HLSLForStatement* forStatement = static_cast<HLSLForStatement*>(statement);
            if (forStatement->initialization != NULL && forStatement->isVariableUsedLater)
            {
                m_writer.BeginLine(indent, statement->fileName, statement->line);
                OutputDeclaration(forStatement->initialization, false);
                m_writer.EndLine(";");
            }
            m_writer.BeginLine(indent, statement->fileName, statement->line);
            m_writer.Write("for (");
            if (forStatement->initialization != NULL && !forStatement->isVariableUsedLater)
            {
                OutputDeclaration(forStatement->initialization, false);
            }
            else if (forStatement->initializationWithoutType != NULL)
            {
                OutputExpression(forStatement->initializationWithoutType);
            }
            m_writer.Write("; ");
            if (forStatement->condition != NULL)
            {
                OutputExpression(forStatement->condition, &kBoolType);
            }
            m_writer.Write("; ");
            OutputArgumentList(forStatement->increment, NULL);
            m_writer.EndLine(") {");
            OutputStatements(indent + 1, forStatement->statement, returnType);
            m_writer.WriteLine(indent, "}");
            break;
        }
        case HLSLNodeType_WhileStatement:
        {
            HLSLWhileStatement* whileStatement = static_cast<HLSLWhileStatement*>(statement);
            m_writer.BeginLine(indent, statement->fileName, statement->line);
            m_writer.Write("while (");
            OutputExpression(whileStatement->condition, &kBoolType);
            m_writer.EndLine(") {");
            OutputStatements(indent + 1, whileStatement->statement, returnType);
            m_writer.WriteLine(indent, "}");
            break;
        }
        case HLSLNodeType_BlockStatement:
            m_writer.WriteLine(indent, "{");
            OutputStatements(indent + 1, static_cast<HLSLBlockStatement*>(statement)->statement, returnType);
            m_writer.WriteLine(indent, "}");
            break;
        default:
            ASSERT(0);
            break;
        }
    }
}

void HLSLGenerator::OutputFunction(int indent, HLSLFunction* function)
{
    m_writer.BeginLine(indent, function->fileName, function->line);
    m_writer.Write("%s%s %s%s(", function->returnType.baseType == HLSLBaseType_UserDefined ? m_prefix.c_str() : "", GetTypeName(function->returnType),
                   m_prefix.c_str(), function->name);
    OutputArguments(function->argument);

    if (function->forward)
    {
        m_writer.EndLine(");");
        return;
    }
    m_writer.EndLine(") {");

    // The compiler refuses variables and results without a value, but Direct3D 9 and OpenGL don't.
    for (const HLSLArgument* argument = function->argument; argument != NULL; argument = argument->nextArgument)
    {
        if (argument->modifier == HLSLArgumentModifier_Out)
        {
            m_writer.BeginLine(indent + 1);
            m_writer.Write("%s = ", GetName(argument->name).c_str());
            OutputZero(argument->type);
            m_writer.EndLine(";");
        }
    }

    OutputStatements(indent + 1, function->statement, &function->returnType);

    const HLSLStatement* lastStatement = function->statement;
    while (lastStatement != NULL && lastStatement->nextStatement != NULL)
    {
        lastStatement = lastStatement->nextStatement;
    }
    if (function->returnType.baseType != HLSLBaseType_Void && (lastStatement == NULL || lastStatement->nodeType != HLSLNodeType_ReturnStatement))
    {
        m_writer.BeginLine(indent + 1);
        m_writer.Write("return ");
        OutputZero(function->returnType);
        m_writer.EndLine(";");
    }
    m_writer.WriteLine(indent, "}");
}

void HLSLGenerator::OutputArguments(const HLSLArgument* argument)
{
    for (; argument != NULL; argument = argument->nextArgument)
    {
        if (IsSamplerType(argument->type))
        {
            const char* textureType = GetTextureType(argument->type);
            if (textureType == NULL)
            {
                Error("The type of the parameter '%s' is not supported", argument->name);
                return;
            }
            std::string const name = GetName(argument->name);
            m_writer.Write("%s %s, SamplerState %s_state", textureType, name.c_str(), name.c_str());
        }
        else
        {
            m_writer.Write("%s", argument->modifier == HLSLArgumentModifier_Out ? "out " : argument->modifier == HLSLArgumentModifier_Inout ? "inout " : "");
            m_writer.Write("%s%s ", argument->type.baseType == HLSLBaseType_UserDefined ? m_prefix.c_str() : "", GetTypeName(argument->type));
            OutputDeclarationBody(argument->type, argument->name);
        }
        if (argument->nextArgument != NULL)
        {
            m_writer.Write(", ");
        }
    }
}

void HLSLGenerator::OutputDeclaration(HLSLDeclaration* declaration, bool isGlobal)
{
    const HLSLType& type = declaration->type;
    if (IsSamplerType(type))
    {
        const char* textureType = GetTextureType(type);
        if (textureType == NULL || !isGlobal)
        {
            Error("The type of the sampler '%s' is not supported", declaration->name);
            return;
        }
        for (; declaration != NULL; declaration = declaration->nextDeclaration)
        {
            m_writer.Write("%s %s; SamplerState %s_state%s", textureType, declaration->name, declaration->name, declaration->nextDeclaration != NULL ? "; " : "");
        }
        return;
    }

    // Without "static", global variables are uniforms.
    bool const isUniform = isGlobal && (type.flags & HLSLTypeFlag_Uniform);
    m_writer.Write("%s%s%s ", isGlobal && !isUniform ? "static " : "", type.baseType == HLSLBaseType_UserDefined ? m_prefix.c_str() : "", GetTypeName(type));

    for (; declaration != NULL; declaration = declaration->nextDeclaration)
    {
        OutputDeclarationBody(declaration->type, declaration->name);
        if (declaration->assignment != NULL)
        {
            m_writer.Write(" = ");
            m_isInitialValue = true;
            OutputInitialValue(declaration);
            m_isInitialValue = false;
        }
        else if (!isUniform)
        {
            m_writer.Write(" = ");
            OutputZero(declaration->type);
        }
        if (declaration->nextDeclaration != NULL)
        {
            m_writer.Write(", ");
        }
    }
}

void HLSLGenerator::OutputHiddenVariables(int indent, HLSLDeclaration* declaration)
{
    // In "float x = x;", the second x is the new variable in HLSL, but the one it hides in GLSL. Use the latter, it has a value.
    struct FindNameVisitor : HLSLTreeVisitor
    {
        const char* name{NULL};
        const HLSLIdentifierExpression* found{NULL};

        void VisitIdentifierExpression(HLSLIdentifierExpression* node) override
        {
            found = String_Equal(node->name, name) ? node : found;
        }
    };

    m_hiddenVariables.clear();
    for (; declaration != NULL; declaration = declaration->nextDeclaration)
    {
        FindNameVisitor visitor;
        visitor.name = declaration->name;
        for (HLSLExpression* value = declaration->assignment; value != NULL; value = value->nextExpression)
        {
            visitor.VisitExpression(value);
        }
        if (visitor.found == NULL || !IsNumericType(visitor.found->expressionType) || visitor.found->expressionType.array)
        {
            continue;
        }

        std::string const name = GetName(declaration->name);
        m_writer.WriteLine(indent, "%s hidden_%s = %s;", GetTypeName(visitor.found->expressionType), name.c_str(), name.c_str());
        m_hiddenVariables.insert(declaration->name);
    }
}

void HLSLGenerator::OutputDeclarationBody(const HLSLType& type, const char* name)
{
    m_writer.Write("%s", GetName(name).c_str());
    OutputArraySize(type);
}

void HLSLGenerator::OutputArraySize(const HLSLType& type)
{
    if (!type.array)
    {
        return;
    }

    int arraySize = 0;
    m_writer.Write("[");
    if (type.arraySize != NULL && m_tree->GetExpressionValue(type.arraySize, arraySize))
    {
        m_writer.Write("%d", arraySize);
    }
    else if (type.arraySize != NULL)
    {
        OutputExpression(type.arraySize);
    }
    m_writer.Write("]");
}

void HLSLGenerator::OutputInitialValue(HLSLDeclaration* declaration)
{
    HLSLExpression* value = declaration->assignment;
    if (!declaration->type.array && value->nextExpression == NULL)
    {
        OutputExpression(value, &declaration->type);
        return;
    }
    if (declaration->type.array && value->nextExpression == NULL && value->expressionType.array)
    {
        OutputExpression(value);
        return;
    }

    // The values can be a flat list, or vectors of any size.
    m_writer.Write("{ ");
    OutputArgumentList(value, NULL);
    m_writer.Write(" }");
}

void HLSLGenerator::OutputZero(const HLSLType& type)
{
    m_writer.Write("(%s%s", type.baseType == HLSLBaseType_UserDefined ? m_prefix.c_str() : "", GetTypeName(type));
    OutputArraySize(type);
    m_writer.Write(")0");
}

void HLSLGenerator::OutputExpression(HLSLExpression* expression, const HLSLType* dstType)
{
    const HLSLType& type = expression->expressionType;
    if (dstType == NULL || dstType->baseType == type.baseType || !IsNumericType(*dstType) || !IsNumericType(type) || type.array || dstType->array)
    {
        OutputExpressionWithoutCast(expression);
        return;
    }

    int const components = GetComponentCount(type);
    int const dstComponents = GetComponentCount(*dstType);
    if (IsVectorType(type) && IsVectorType(*dstType) && components < dstComponents)
    {
        // Not valid in HLSL, but accepted by the parser.
        m_writer.Write("%s(", GetTypeName(*dstType));
        OutputExpressionWithoutCast(expression);
        for (int i = components; i < dstComponents; ++i)
        {
            m_writer.Write(", 0");
        }
        m_writer.Write(")");
        return;
    }

    m_writer.Write("((%s)(", GetTypeName(*dstType));
    OutputExpressionWithoutCast(expression);
    m_writer.Write("))");
}

void HLSLGenerator::OutputExpressionWithoutCast(HLSLExpression* expression)
{
    switch (expression->nodeType)
    {
    case HLSLNodeType_IdentifierExpression:
    {
        const char* const name = static_cast<HLSLIdentifierExpression*>(expression)->name;
        bool const isHidden = m_isInitialValue && m_hiddenVariables.count(name) != 0;
        m_writer.Write("%s%s", isHidden ? "hidden_" : "", GetName(name).c_str());
        break;
    }
    case HLSLNodeType_ConstructorExpression:
        OutputConstructor(static_cast<HLSLConstructorExpression*>(expression));
        break;
    case HLSLNodeType_CastingExpression:
    {
        HLSLCastingExpression* castingExpression = static_cast<HLSLCastingExpression*>(expression);
        if (IsNumericType(castingExpression->type) && !castingExpression->type.array)
        {
            OutputExpression(castingExpression->expression, &castingExpression->type);
        }
        else
        {
            m_writer.Write("((%s%s", castingExpression->type.baseType == HLSLBaseType_UserDefined ? m_prefix.c_str() : "", GetTypeName(castingExpression->type));
            OutputArraySize(castingExpression->type);
            m_writer.Write(")(");
            OutputExpression(castingExpression->expression);
            m_writer.Write("))");
        }
        break;
    }
    case HLSLNodeType_LiteralExpression:
    {
        HLSLLiteralExpression* literalExpression = static_cast<HLSLLiteralExpression*>(expression);
        if (literalExpression->type == HLSLBaseType_Float)
        {
            if (!std::isfinite(literalExpression->fValue))
            {
                m_writer.Write("asfloat(%s)", std::isnan(literalExpression->fValue) ? "0x7fc00000u" : literalExpression->fValue > 0.0f ? "0x7f800000u" : "0xff800000u");
                break;
            }
            // Doesn't use the system locale.
            char buffer[64];
            String_FormatFloat(buffer, sizeof(buffer), literalExpression->fValue);
            m_writer.Write("%s", buffer);
        }
        else if (literalExpression->type == HLSLBaseType_Bool)
        {
            m_writer.Write("%s", literalExpression->bValue ? "true" : "false");
        }
        else
        {
            m_writer.Write("%d", literalExpression->iValue);
        }
        break;
    }
    case HLSLNodeType_UnaryExpression:
        OutputUnaryExpression(static_cast<HLSLUnaryExpression*>(expression));
        break;
    case HLSLNodeType_BinaryExpression:
        OutputBinaryExpression(static_cast<HLSLBinaryExpression*>(expression));
        break;
    case HLSLNodeType_ConditionalExpression:
    {
        HLSLConditionalExpression* conditionalExpression = static_cast<HLSLConditionalExpression*>(expression);
        m_writer.Write("(");
        OutputExpression(conditionalExpression->condition, IsVectorType(conditionalExpression->condition->expressionType) ? NULL : &kBoolType);
        m_writer.Write(" ? ");
        OutputExpression(conditionalExpression->trueExpression, &conditionalExpression->expressionType);
        m_writer.Write(" : ");
        OutputExpression(conditionalExpression->falseExpression, &conditionalExpression->expressionType);
        m_writer.Write(")");
        break;
    }
    case HLSLNodeType_MemberAccess:
    {
        HLSLMemberAccess* memberAccess = static_cast<HLSLMemberAccess*>(expression);
        bool const isField = memberAccess->object->expressionType.baseType == HLSLBaseType_UserDefined;
        m_writer.Write("(");
        OutputExpression(memberAccess->object);
        m_writer.Write(").%s%s", isField ? m_prefix.c_str() : "", memberAccess->field);
        break;
    }
    case HLSLNodeType_ArrayAccess:
    {
        HLSLArrayAccess* arrayAccess = static_cast<HLSLArrayAccess*>(expression);
        OutputExpression(arrayAccess->array);
        m_writer.Write("[");
        OutputExpression(arrayAccess->index, &kIntType);
        m_writer.Write("]");
        break;
    }
    case HLSLNodeType_FunctionCall:
        OutputFunctionCall(static_cast<HLSLFunctionCall*>(expression));
        break;
    default:
        Error("Unknown expression");
        break;
    }
}

void HLSLGenerator::OutputConstructor(HLSLConstructorExpression* expression)
{
    if (expression->argument != NULL && expression->argument->nextExpression == NULL && IsNumericType(expression->type))
    {
        // A vector can't be constructed from one value, but converted.
        OutputExpression(expression->argument, &expression->type);
        return;
    }

    m_writer.Write("%s%s(", expression->type.baseType == HLSLBaseType_UserDefined ? m_prefix.c_str() : "", GetTypeName(expression->type));
    OutputArgumentList(expression->argument, NULL);
    m_writer.Write(")");
}

void HLSLGenerator::OutputUnaryExpression(HLSLUnaryExpression* expression)
{
    const char* before = "";
    const char* after  = "";
    switch (expression->unaryOp)
    {
    case HLSLUnaryOp_Negative:      before = "-";  break;
    case HLSLUnaryOp_Positive:      before = "+";  break;
    case HLSLUnaryOp_Not:           before = "!";  break;
    case HLSLUnaryOp_PreIncrement:  before = "++"; break;
    case HLSLUnaryOp_PreDecrement:  before = "--"; break;
    case HLSLUnaryOp_PostIncrement: after  = "++"; break;
    case HLSLUnaryOp_PostDecrement: after  = "--"; break;
    case HLSLUnaryOp_BitNot:        before = "~";  break;
    }
    m_writer.Write("(%s", before);
    OutputExpression(expression->expression, expression->unaryOp == HLSLUnaryOp_Not ? &expression->expressionType : NULL);
    m_writer.Write("%s)", after);
}

void HLSLGenerator::OutputMultiplication(HLSLExpression* factor1, HLSLExpression* factor2, const HLSLType& type)
{
    // The result can only differ if one value is 0 while the other one is infinite.
    bool const isPlain = !IsFloatVectorOrScalar(type) || IsNonZeroConstant(m_tree, factor1) || IsNonZeroConstant(m_tree, factor2);
    m_writer.Write("%s(", isPlain ? "" : "dx_mul");
    OutputExpression(factor1, &type);
    m_writer.Write("%s", isPlain ? " * " : ", ");
    OutputExpression(factor2, &type);
    m_writer.Write(")");
}

void HLSLGenerator::OutputDivision(HLSLExpression* dividend, HLSLExpression* divisor, const HLSLType& type)
{
    bool const isPlain = !IsFloatVectorOrScalar(type) || IsNonZeroConstant(m_tree, divisor);
    m_writer.Write("%s(", isPlain ? "" : IsConstantValue(divisor) ? "dx_divc" : "dx_div");
    OutputExpression(dividend, &type);
    m_writer.Write("%s", isPlain ? " / " : ", ");
    OutputExpression(divisor, &type);
    m_writer.Write(")");
}

void HLSLGenerator::OutputBinaryExpression(HLSLBinaryExpression* expression)
{
    HLSLExpression* const left = expression->expression1;
    HLSLExpression* const right = expression->expression2;
    const HLSLType& type = expression->expressionType;

    if (expression->binaryOp == HLSLBinaryOp_Mul)
    {
        OutputMultiplication(left, right, type);
        return;
    }
    if (expression->binaryOp == HLSLBinaryOp_Div)
    {
        OutputDivision(left, right, type);
        return;
    }
    if (expression->binaryOp == HLSLBinaryOp_Mod && baseTypeDescriptions[type.baseType].numericType == NumericType_Float)
    {
        m_writer.Write("dx_fmod(");
        OutputExpression(left, &type);
        m_writer.Write(", ");
        OutputExpression(right, &type);
        m_writer.Write(")");
        return;
    }
    if ((expression->binaryOp == HLSLBinaryOp_MulAssign || expression->binaryOp == HLSLBinaryOp_DivAssign) &&
        IsFloatVectorOrScalar(type) && IsFloatVectorOrScalar(left->expressionType) && IsSimpleLValue(left))
    {
        m_writer.Write("(");
        OutputExpression(left);
        m_writer.Write(" = ");
        if (expression->binaryOp == HLSLBinaryOp_MulAssign)
        {
            OutputMultiplication(left, right, type);
        }
        else
        {
            OutputDivision(left, right, type);
        }
        m_writer.Write(")");
        return;
    }

    const char* op = "?";
    HLSLType comparedType;
    const HLSLType* leftType = NULL;
    const HLSLType* rightType = NULL;
    switch (expression->binaryOp)
    {
    case HLSLBinaryOp_And:          op = " && "; leftType = rightType = &type; break;
    case HLSLBinaryOp_Or:           op = " || "; leftType = rightType = &type; break;
    case HLSLBinaryOp_Add:          op = " + ";  leftType = rightType = &type; break;
    case HLSLBinaryOp_Sub:          op = " - ";  leftType = rightType = &type; break;
    case HLSLBinaryOp_Mod:          op = " % ";  leftType = rightType = &type; break;
    case HLSLBinaryOp_Less:         op = " < ";  break;
    case HLSLBinaryOp_Greater:      op = " > ";  break;
    case HLSLBinaryOp_LessEqual:    op = " <= "; break;
    case HLSLBinaryOp_GreaterEqual: op = " >= "; break;
    case HLSLBinaryOp_Equal:        op = " == "; break;
    case HLSLBinaryOp_NotEqual:     op = " != "; break;
    case HLSLBinaryOp_BitAnd:       op = " & ";  break;
    case HLSLBinaryOp_BitOr:        op = " | ";  break;
    case HLSLBinaryOp_BitXor:       op = " ^ ";  break;
    case HLSLBinaryOp_Assign:       op = " = ";  rightType = &type; break;
    case HLSLBinaryOp_AddAssign:    op = " += "; rightType = &type; break;
    case HLSLBinaryOp_SubAssign:    op = " -= "; rightType = &type; break;
    case HLSLBinaryOp_MulAssign:    op = " *= "; rightType = &type; break;
    case HLSLBinaryOp_DivAssign:    op = " /= "; rightType = &type; break;
    case HLSLBinaryOp_Comma:        op = ", ";   break;
    default:
        ASSERT(0);
    }
    if (IsCompareOp(expression->binaryOp))
    {
        comparedType = GetComparedVectorType(left->expressionType, right->expressionType, expression->binaryOp);
        leftType = rightType = &comparedType;
    }

    m_writer.Write("(");
    OutputExpression(left, leftType);
    m_writer.Write("%s", op);
    OutputExpression(right, rightType);
    m_writer.Write(")");
}

void HLSLGenerator::OutputArgumentList(HLSLExpression* expression, const HLSLArgument* argument)
{
    for (; expression != NULL; expression = expression->nextExpression)
    {
        if (argument != NULL && IsSamplerType(argument->type))
        {
            if (expression->nodeType != HLSLNodeType_IdentifierExpression)
            {
                Error("Samplers can only be used by their names");
                return;
            }
            std::string const name = GetName(static_cast<HLSLIdentifierExpression*>(expression)->name);
            m_writer.Write("%s, %s_state", name.c_str(), name.c_str());
        }
        else
        {
            // The function writes to the variable itself, not to a converted value.
            bool const isWritten = argument != NULL && (argument->modifier == HLSLArgumentModifier_Out || argument->modifier == HLSLArgumentModifier_Inout);
            OutputExpression(expression, argument != NULL && !isWritten ? &argument->type : NULL);
        }
        if (expression->nextExpression != NULL)
        {
            m_writer.Write(", ");
        }
        if (argument != NULL)
        {
            argument = argument->nextArgument;
        }
    }
}

void HLSLGenerator::OutputFunctionCall(HLSLFunctionCall* functionCall)
{
    const HLSLFunction* const function = functionCall->function;
    const char* const name = function->name;

    if (m_functions.count(function) != 0)
    {
        m_writer.Write("%s%s(", m_prefix.c_str(), name);
        OutputArgumentList(functionCall->argument, function->argument);
        m_writer.Write(")");
        return;
    }

    if (strncmp(name, "tex", 3) == 0)
    {
        OutputTextureRead(functionCall);
        return;
    }

    if (String_Equal(name, "pow"))
    {
        OutputPower(functionCall->argument, functionCall->argument->nextExpression, function->returnType);
        return;
    }

    if (String_Equal(name, "round"))
    {
        // Direct3D 9 always rounds halves up, Direct3D 11 to the next even number.
        m_writer.Write("floor((");
        OutputArgumentList(functionCall->argument, function->argument);
        m_writer.Write(") + 0.5)");
        return;
    }

    if (HasOutputs(functionCall))
    {
        // The outputs are written, so they can't be converted. There are overloads for all combinations.
        m_writer.Write("dx_%s(", name);
        OutputExpression(functionCall->argument, &function->argument->type);
        m_writer.Write(", ");
        OutputArgumentList(functionCall->argument->nextExpression, NULL);
        m_writer.Write(")");
        return;
    }

    // In shader model 3, these ignore the sign.
    const char* const absoluteFunctions[] = {"rsqrt", "sqrt", "log", "log2", "log10"};
    for (const char* absoluteFunction : absoluteFunctions)
    {
        if (String_Equal(name, absoluteFunction))
        {
            m_writer.Write("%s(abs(", name);
            OutputArgumentList(functionCall->argument, function->argument);
            m_writer.Write("))");
            return;
        }
    }

    // Replaced by the helper functions above.
    const char* const replacedFunctions[] = {"normalize", "fmod", "atan2", "tanh", "acos", "asin"};
    bool isReplaced = false;
    for (const char* replacedFunction : replacedFunctions)
    {
        isReplaced = isReplaced || String_Equal(name, replacedFunction);
    }

    m_writer.Write("%s%s(", isReplaced ? "dx_" : "", name);
    OutputArgumentList(functionCall->argument, function->argument);
    m_writer.Write(")");
}

void HLSLGenerator::OutputPower(HLSLExpression* base, HLSLExpression* exponent, const HLSLType& type)
{
    // The Direct3D 9 compiler replaces constant whole exponents with multiplications, so the result of an odd one keeps
    // the sign of the base. In a constant vector, it only does so for components which are exactly 1.
    const char* function = "dx_pow";
    float values[4];
    int const components = m_tree->GetExpressionValue(exponent, values);
    if (components == 1 && values[0] == 1.0f)
    {
        m_writer.Write("(");
        OutputExpression(base, &type);
        m_writer.Write(")");
        return;
    }
    if (components == 1 && std::fmod(std::fabs(values[0]), 2.0f) == 1.0f)
    {
        function = "dx_pow_odd";
    }
    for (int i = 0; components > 1 && i < components; ++i)
    {
        if (values[i] == 1.0f)
        {
            function = "dx_pow_vec";
        }
    }

    m_writer.Write("%s(", function);
    OutputExpression(base, &type);
    m_writer.Write(", ");
    OutputExpression(exponent, &type);
    m_writer.Write(")");
}

void HLSLGenerator::OutputTextureRead(HLSLFunctionCall* functionCall)
{
    const HLSLFunction* const function = functionCall->function;
    HLSLExpression* const sampler = functionCall->argument;
    if (sampler == NULL || sampler->nodeType != HLSLNodeType_IdentifierExpression || sampler->nextExpression == NULL)
    {
        Error("Function '%s' is not supported", function->name);
        return;
    }

    std::string const texture = GetName(static_cast<HLSLIdentifierExpression*>(sampler)->name);
    HLSLExpression* const coordinates = sampler->nextExpression;
    const HLSLType* const coordinateType = &function->argument->nextArgument->type;
    bool const isFlat = sampler->expressionType.baseType == HLSLBaseType_Sampler2D || sampler->expressionType.baseType == HLSLBaseType_Sampler;
    const char* const position = isFlat ? "xy" : "xyz";
    const char* const suffix = function->name + (strncmp(function->name, "texCUBE", 7) == 0 ? 7 : 5);

    std::vector<HLSLExpression*> extra;
    for (HLSLExpression* argument = coordinates->nextExpression; argument != NULL; argument = argument->nextExpression)
    {
        extra.push_back(argument);
    }

    auto const writeCoordinates = [&](const char* components) {
        m_writer.Write("(");
        OutputExpression(coordinates, coordinateType);
        m_writer.Write(").%s", components);
    };

    bool const noGradients = (m_flags & Flag_NoGradients) != 0;
    if ((String_Equal(suffix, "") || String_Equal(suffix, "Array")) && extra.empty())
    {
        m_writer.Write("%s.%s(%s_state, ", texture.c_str(), noGradients ? "SampleLevel" : "Sample", texture.c_str());
        writeCoordinates(position);
        m_writer.Write("%s)", noGradients ? ", 0" : "");
    }
    else if (String_Equal(suffix, "proj") && extra.empty())
    {
        m_writer.Write("%s.%s(%s_state, ", texture.c_str(), noGradients ? "SampleLevel" : "Sample", texture.c_str());
        writeCoordinates("xy");
        m_writer.Write(" / ");
        writeCoordinates("w");
        m_writer.Write("%s)", noGradients ? ", 0" : "");
    }
    else if ((String_Equal(suffix, "lod") || String_Equal(suffix, "bias")) && extra.empty())
    {
        m_writer.Write("%s.%s(%s_state, ", texture.c_str(), String_Equal(suffix, "lod") || noGradients ? "SampleLevel" : "SampleBias", texture.c_str());
        writeCoordinates(position);
        m_writer.Write(", ");
        writeCoordinates("w");
        m_writer.Write(")");
    }
    else if ((String_Equal(suffix, "") || String_Equal(suffix, "grad")) && extra.size() == 2)
    {
        m_writer.Write("%s.SampleGrad(%s_state, ", texture.c_str(), texture.c_str());
        writeCoordinates(position);
        for (HLSLExpression* gradient : extra)
        {
            m_writer.Write(", ");
            OutputExpression(gradient, coordinateType);
        }
        m_writer.Write(")");
    }
    else
    {
        Error("Function '%s' is not supported", function->name);
    }
}

void HLSLGenerator::Error(const char* format, ...)
{
    // Only report the first one.
    if (m_error)
    {
        return;
    }
    m_error = true;

    va_list arg;
    va_start(arg, format);
    Log_ErrorArgList(format, arg);
    va_end(arg);
}

}
