//=============================================================================
//
// Render/GLSLGenerator.cpp
//
// Created by Max McGuire (max@unknownworlds.com)
// Copyright (c) 2013, Unknown Worlds Entertainment, Inc.
//
//=============================================================================

#include <cmath>
#include "GLSLGenerator.h"
#include "HLSLParser.h"
#include "HLSLTree.h"

//#include "Engine/String.h"
//#include "Engine/Log.h"
#include "Engine.h"

#include <stdarg.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include <string>

namespace M4
{

static const HLSLType kFloatType(HLSLBaseType_Float);
static const HLSLType kUintType(HLSLBaseType_Uint);
static const HLSLType kIntType(HLSLBaseType_Int);
static const HLSLType kBoolType(HLSLBaseType_Bool);

// These are reserved words in GLSL that aren't reserved in HLSL.
const char* GLSLGenerator::s_reservedWord[] =
    {
        "output",
        "input",
        "mod",
        "mix",
        "fract",
        "dFdx",
        "dFdy",
        "filter",
		"main",
        "sample",
        "noise1",
        "noise2",
        "noise3",
        "noise4",
        "flat",
        "smooth",
        "noperspective",
        "centroid",
        "layout",
        "attribute",
        "varying",
        "invariant",
        "precision",
        "highp",
        "mediump",
        "lowp",
        "coherent",
        "volatile",
        "restrict",
        "readonly",
        "writeonly",
        "resource",
        "patch",
        "subroutine",
        "common",
        "partition",
        "active",
        "class",
        "union",
        "enum",
        "typedef",
        "template",
        "this",
        "packed",
        "goto",
        "switch",
        "case",
        "default",
        "noinline",
        "public",
        "external",
        "interface",
        "long",
        "short",
        "fixed",
        "unsigned",
        "superp",
        "cast",
        "namespace",
        "using",
        "vec2",
        "vec3",
        "vec4",
        "ivec2",
        "ivec3",
        "ivec4",
        "bvec2",
        "bvec3",
        "bvec4",
        "uvec2",
        "uvec3",
        "uvec4",
        "mat2",
        "mat3",
        "mat4",
        "lessThan",
        "lessThanEqual",
        "greaterThan",
        "greaterThanEqual",
        "equal",
        "notEqual",
        "not",
        "inverse",
        "outerProduct",
        "matrixCompMult",
        "inversesqrt",
    };

static const char* GetTypeName(const HLSLType& type)
{
    switch (type.baseType)
    {
    case HLSLBaseType_Void:         return "void";
    case HLSLBaseType_Float:        return "float";
    case HLSLBaseType_Float2:       return "vec2";
    case HLSLBaseType_Float3:       return "vec3";
    case HLSLBaseType_Float4:       return "vec4";
    case HLSLBaseType_Float2x4:     return "mat4x2";
    case HLSLBaseType_Float2x3:     return "mat3x2";
    case HLSLBaseType_Float2x2:     return "mat2";
    case HLSLBaseType_Float3x4:     return "mat4x3";
    case HLSLBaseType_Float3x3:     return "mat3";
    case HLSLBaseType_Float3x2:     return "mat2x3";
    case HLSLBaseType_Float4x4:     return "mat4";
    case HLSLBaseType_Float4x3:     return "mat3x4";
    case HLSLBaseType_Float4x2:     return "mat2x4";
    case HLSLBaseType_Bool:         return "bool";
	case HLSLBaseType_Bool2:        return "bvec2";
	case HLSLBaseType_Bool3:        return "bvec3";
	case HLSLBaseType_Bool4:        return "bvec4";
    case HLSLBaseType_Int:          return "int";
    case HLSLBaseType_Int2:         return "ivec2";
    case HLSLBaseType_Int3:         return "ivec3";
    case HLSLBaseType_Int4:         return "ivec4";
    case HLSLBaseType_Uint:         return "uint";
    case HLSLBaseType_Uint2:        return "uvec2";
    case HLSLBaseType_Uint3:        return "uvec3";
    case HLSLBaseType_Uint4:        return "uvec4";
    case HLSLBaseType_Texture:      return "texture";
    case HLSLBaseType_Sampler:      return "sampler";
    case HLSLBaseType_Sampler2D:    return "sampler2D";
    case HLSLBaseType_Sampler3D:    return "sampler3D";
    case HLSLBaseType_SamplerCube:  return "samplerCube";
    case HLSLBaseType_Sampler2DMS:  return "sampler2DMS";
    case HLSLBaseType_Sampler2DArray:  return "sampler2DArray";
    case HLSLBaseType_UserDefined:  return type.typeName;
    default:
        ASSERT(0);
        return "?";
    }
}

static bool GetCanImplicitCast(const HLSLType& srcType, const HLSLType& dstType)
{
    return srcType.baseType == dstType.baseType;
}

/** True for the built-in functions which write to all of their arguments except the first one. */
bool HasOutputs(const HLSLFunctionCall* functionCall)
{
    const char* const name = functionCall->function->name;
    return functionCall->numArguments > 1 && functionCall->function->statement == NULL &&
           (String_Equal(name, "modf") || String_Equal(name, "frexp") || String_Equal(name, "sincos"));
}

static int GetFunctionArguments(HLSLFunctionCall* functionCall, HLSLExpression* expression[], int maxArguments)
{
    HLSLExpression* argument = functionCall->argument;
    int numArguments = 0;
    while (argument != NULL)
    {
        if (numArguments < maxArguments)
        {
            expression[numArguments] = argument;
        }
        argument = argument->nextExpression;
        ++numArguments;
    }
    return numArguments;
}

bool IsFloatVectorOrScalar(const HLSLType& type)
{
    return !type.array && type.baseType >= HLSLBaseType_Float && type.baseType <= HLSLBaseType_Float4;
}

static bool IsNonZeroLiteral(const HLSLExpression* expression)
{
    if (expression->nodeType != HLSLNodeType_LiteralExpression)
    {
        return false;
    }
    const HLSLLiteralExpression* literal = static_cast<const HLSLLiteralExpression*>(expression);
    return literal->type == HLSLBaseType_Float ? literal->fValue != 0.0f : literal->iValue != 0;
}

/* True if the value is known at compile time: numbers, and vectors made of numbers. */
bool IsConstantValue(const HLSLExpression* expression)
{
    switch (expression->nodeType)
    {
        case HLSLNodeType_LiteralExpression:
            return true;

        case HLSLNodeType_UnaryExpression: {
            const HLSLUnaryExpression* unary = static_cast<const HLSLUnaryExpression*>(expression);
            return (unary->unaryOp == HLSLUnaryOp_Negative || unary->unaryOp == HLSLUnaryOp_Positive) && IsConstantValue(unary->expression);
        }

        case HLSLNodeType_CastingExpression:
            return IsConstantValue(static_cast<const HLSLCastingExpression*>(expression)->expression);

        case HLSLNodeType_ConstructorExpression:
            for (const HLSLExpression* argument = static_cast<const HLSLConstructorExpression*>(expression)->argument; argument != NULL; argument = argument->nextExpression)
            {
                if (!IsConstantValue(argument))
                {
                    return false;
                }
            }
            return true;

        default:
            return false;
    }
}

/* True if the expression can be written twice without repeating a side effect. */
bool IsNonZeroConstant(HLSLTree* tree, HLSLExpression* expression)
{
    if (!IsConstantValue(expression))
    {
        return false;
    }

    float values[4];
    int const components = tree->GetExpressionValue(expression, values);
    for (int i = 0; i < components; ++i)
    {
        if (values[i] == 0.0f || !std::isfinite(values[i]))
        {
            return false;
        }
    }
    return components > 0;
}

bool IsSimpleLValue(const HLSLExpression* expression)
{
    while (expression->nodeType == HLSLNodeType_MemberAccess)
    {
        expression = static_cast<const HLSLMemberAccess*>(expression)->object;
    }
    return expression->nodeType == HLSLNodeType_IdentifierExpression;
}

GLSLGenerator::GLSLGenerator() :
    m_writer(/* writeFileNames= */ false)
{
    m_tree                      = NULL;
    m_entryName                 = NULL;
    m_target                    = Target_VertexShader;
#ifdef USE_GLES
    m_version                   = Version_300_ES;
#else
    m_version                   = Version_330;
#endif

    m_versionLegacy             = false;
    m_inAttribPrefix            = NULL;
    m_outAttribPrefix           = NULL;
    m_error                     = false;
    m_matrixRowFunction[0]      = 0;
    m_setMatrixRowFunction[0]   = 0;
    m_frexpFunction[0]          = 0;
    m_matrixCtorFunction[0]     = 0;
    m_matrixMulFunction[0]      = 0;
    m_clipFunction[0]           = 0;
    m_tex2DlodFunction[0]       = 0;
    m_tex2DbiasFunction[0]      = 0;
    m_tex3DlodFunction[0]       = 0;
    m_texCUBEbiasFunction[0]    = 0;
    m_texCUBElodFunction[0]     = 0;
    m_scalarSwizzle2Function[0] = 0;
    m_scalarSwizzle3Function[0] = 0;
    m_scalarSwizzle4Function[0] = 0;
    m_sinCosFunction[0]         = 0;
    m_bvecTernary[0]            = 0;
    m_modfFunction[0]           = 0;
    m_acosFunction[0]           = 0;
    m_asinFunction[0]           = 0;
    m_altMultFunction[0]        = 0;
    m_altDivFunction[0]         = 0;
    m_constantDivFunction[0]    = 0;
    m_altNormalizeFunction[0]   = 0;
    m_altPowFunction[0]         = 0;
    m_oddPowFunction[0]         = 0;
    m_vectorPowFunction[0]      = 0;
    m_fmodFunction[0]           = 0;
    m_atan2Function[0]          = 0;
    m_outputPosition            = false;
    m_outputTargets             = 0;
}

bool GLSLGenerator::Generate(HLSLTree* tree, Target target, Version version, const char* entryName, const Options& options)
{

    m_tree      = tree;
    m_entryName = entryName;
    m_target    = target;
    m_version   = version;
    m_versionLegacy = (version == Version_110 || version == Version_120 || version == Version_100_ES);
    m_options   = options;

    globalVarsAssignments.clear();

    ChooseUniqueName("matrix_row", m_matrixRowFunction, sizeof(m_matrixRowFunction));
    ChooseUniqueName("set_matrix_row", m_setMatrixRowFunction, sizeof(m_setMatrixRowFunction));
    ChooseUniqueName("frexp_dx", m_frexpFunction, sizeof(m_frexpFunction));
    ChooseUniqueName("matrix_ctor", m_matrixCtorFunction, sizeof(m_matrixCtorFunction));
    ChooseUniqueName("matrix_mul", m_matrixMulFunction, sizeof(m_matrixMulFunction));
    ChooseUniqueName("clip", m_clipFunction, sizeof(m_clipFunction));
    ChooseUniqueName("tex2Dlod", m_tex2DlodFunction, sizeof(m_tex2DlodFunction));
    ChooseUniqueName("tex2Dbias", m_tex2DbiasFunction, sizeof(m_tex2DbiasFunction));
    ChooseUniqueName("tex2Dgrad", m_tex2DgradFunction, sizeof(m_tex2DgradFunction));
    ChooseUniqueName("tex3Dlod", m_tex3DlodFunction, sizeof(m_tex3DlodFunction));
    ChooseUniqueName("texCUBEbias", m_texCUBEbiasFunction, sizeof(m_texCUBEbiasFunction));
	ChooseUniqueName( "texCUBElod", m_texCUBElodFunction, sizeof( m_texCUBElodFunction ) );
	ChooseUniqueName( "modf", m_modfFunction, sizeof( m_modfFunction ) );
	ChooseUniqueName( "acos", m_acosFunction, sizeof( m_acosFunction ) );
	ChooseUniqueName( "asin", m_asinFunction, sizeof( m_asinFunction ) );
	ChooseUniqueName( "mult", m_altMultFunction, sizeof( m_altMultFunction ) );
	ChooseUniqueName( "divd", m_altDivFunction, sizeof( m_altDivFunction ) );
	ChooseUniqueName( "divc", m_constantDivFunction, sizeof( m_constantDivFunction ) );
	ChooseUniqueName( "normalize_dx", m_altNormalizeFunction, sizeof( m_altNormalizeFunction ) );
	ChooseUniqueName( "pow_dx", m_altPowFunction, sizeof( m_altPowFunction ) );
	ChooseUniqueName( "pow_odd", m_oddPowFunction, sizeof( m_oddPowFunction ) );
	ChooseUniqueName( "pow_vec", m_vectorPowFunction, sizeof( m_vectorPowFunction ) );
	ChooseUniqueName( "fmod_dx", m_fmodFunction, sizeof( m_fmodFunction ) );
	ChooseUniqueName( "atan2_dx", m_atan2Function, sizeof( m_atan2Function ) );

    for (int i = 0; i < s_numReservedWords; ++i)
    {
        ChooseUniqueName( s_reservedWord[i], m_reservedWord[i], sizeof(m_reservedWord[i]) );
    }

    // HLSL compilers only compile functions that the entry point uses, but GLSL compilers reject invalid code
    // in any function, e.g. a missing return statement. Don't output the unused ones.
    HideUnusedFunctions(m_tree, m_entryName);

    ChooseUniqueName("m_scalar_swizzle2", m_scalarSwizzle2Function, sizeof(m_scalarSwizzle2Function));
    ChooseUniqueName("m_scalar_swizzle3", m_scalarSwizzle3Function, sizeof(m_scalarSwizzle3Function));
    ChooseUniqueName("m_scalar_swizzle4", m_scalarSwizzle4Function, sizeof(m_scalarSwizzle4Function));

    ChooseUniqueName("sincos", m_sinCosFunction, sizeof(m_sinCosFunction));

	ChooseUniqueName( "bvecTernary", m_bvecTernary, sizeof( m_bvecTernary ) );

    if (target == Target_VertexShader)
    {
        m_inAttribPrefix  = "";
        m_outAttribPrefix = "frag_";
    }
    else
    {
        m_inAttribPrefix  = "frag_";
        m_outAttribPrefix = "rast_";
    }

    m_tree->ReplaceUniformsAssignments(m_entryName);

    HLSLRoot* root = m_tree->GetRoot();
    HLSLStatement* statement = root->statement;

    // Find the entry point function.
    HLSLFunction* entryFunction = FindFunction(root, m_entryName);
    if (entryFunction == NULL)
    {
        Error("Entry point '%s' doesn't exist", m_entryName);
        return false;
    }

    if (m_version == Version_110)
    {
        m_writer.WriteLine(0, "#version 110");
    }
    if (m_version == Version_120)
    {
        m_writer.WriteLine(0, "#version 120");
    }
    else if (m_version == Version_140)
    {
        m_writer.WriteLine(0, "#version 140");

        // Pragmas for NVIDIA.
        m_writer.WriteLine(0, "#pragma optionNV(fastmath on)");
        //m_writer.WriteLine(0, "#pragma optionNV(fastprecision on)");
        m_writer.WriteLine(0, "#pragma optionNV(ifcvt none)");
        m_writer.WriteLine(0, "#pragma optionNV(inline all)");
        m_writer.WriteLine(0, "#pragma optionNV(strict on)");
        m_writer.WriteLine(0, "#pragma optionNV(unroll all)");
    }
    else if (m_version == Version_150)
    {
        m_writer.WriteLine(0, "#version 150");
    }
    else if (m_version == Version_330)
    {
        m_writer.WriteLine(0, "#version 330");
    }
    else if (m_version == Version_100_ES)
    {
        m_writer.WriteLine(0, "#version 100");
        m_writer.WriteLine(0, "precision highp float;");
    }
    else if (m_version == Version_300_ES)
    {
        m_writer.WriteLine(0, "#version 300 es");
        m_writer.WriteLine(0, "precision highp float;");
        m_writer.WriteLine(0, "precision highp sampler3D;");
    }
    else
    {
        Error("Unrecognized target version");
        return false;
    }

    // Output the special functions used to access rows in a matrix.
    for (int columns = 2; columns <= 4; ++columns)
    {
        std::string assignments;
        for (int column = 0; column < columns; ++column)
        {
            std::string const index = std::to_string(column);
            assignments += "m[" + index + "][i] = v[" + index + "]; ";
        }
        for (int rows = 2; rows <= 4 && m_tree->assignsMatrixRow; ++rows)
        {
            if (rows != columns && m_versionLegacy)
            {
                continue;
            }
            std::string const type = rows == columns ? "mat" + std::to_string(rows) : "mat" + std::to_string(columns) + "x" + std::to_string(rows);
            m_writer.WriteLine(0, "vec%d %s(inout %s m, int i, vec%d v) { %sreturn v; }", columns, m_setMatrixRowFunction, type.c_str(), columns, assignments.c_str());
        }
    }
    m_writer.WriteLine(0, "vec2 %s(mat2 m, int i) { return vec2( m[0][i], m[1][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec2 %s(mat2 m, float i_float) { int i=int(i_float); return vec2( m[0][i], m[1][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec2 %s(mat2x3 m, int i) { return vec2( m[0][i], m[1][i]); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec2 %s(mat2x3 m, float i_float) { int i=int(i_float); return vec2( m[0][i], m[1][i]); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec2 %s(mat2x4 m, int i) { return vec2( m[0][i], m[1][i]); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec2 %s(mat2x4 m, float i_float) { int i=int(i_float); return vec2( m[0][i], m[1][i]); }", m_matrixRowFunction);

    m_writer.WriteLine(0, "vec3 %s(mat3 m, int i) { return vec3( m[0][i], m[1][i], m[2][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec3 %s(mat3 m, float i_float) { int i=int(i_float); return vec3( m[0][i], m[1][i], m[2][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec3 %s(mat3x2 m, int i) { return vec3( m[0][i], m[1][i], m[2][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec3 %s(mat3x2 m, float i_float) { int i=int(i_float); return vec3( m[0][i], m[1][i], m[2][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec3 %s(mat3x4 m, int i) { return vec3( m[0][i], m[1][i], m[2][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec3 %s(mat3x4 m, float i_float) { int i=int(i_float); return vec3( m[0][i], m[1][i], m[2][i] ); }", m_matrixRowFunction);

    m_writer.WriteLine(0, "vec4 %s(mat4 m, int i) { return vec4( m[0][i], m[1][i], m[2][i], m[3][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec4 %s(mat4 m, float i_float) { int i=int(i_float); return vec4( m[0][i], m[1][i], m[2][i], m[3][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec4 %s(mat4x3 m, int i) { return vec4( m[0][i], m[1][i], m[2][i], m[3][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec4 %s(mat4x3 m, float i_float) { int i=int(i_float); return vec4( m[0][i], m[1][i], m[2][i], m[3][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec4 %s(mat4x2 m, int i) { return vec4( m[0][i], m[1][i], m[2][i], m[3][i] ); }", m_matrixRowFunction);
    m_writer.WriteLine(0, "vec4 %s(mat4x2 m, float i_float) { int i=int(i_float); return vec4( m[0][i], m[1][i], m[2][i], m[3][i] ); }", m_matrixRowFunction);

    // Output the special function used to do matrix cast for OpenGL 2.0
    if (m_versionLegacy)
    {
        m_writer.WriteLine(0, "mat3 %s(mat4 m) { return mat3(m[0][0], m[0][1], m[0][2], m[1][0], m[1][1], m[1][2], m[2][0], m[2][1], m[2][2]); }", m_matrixCtorFunction);
    }

    // Output the special functions used for matrix multiplication lowering
    // They make sure glsl-optimizer can fold expressions better
    if (m_tree->NeedsFunction("mul") && (m_options.flags & Flag_LowerMatrixMultiplication))
    {
        m_writer.WriteLine(0, "vec2 %s(mat2 m, vec2 v) { return m[0] * v.x + m[1] * v.y; }", m_matrixMulFunction);
        m_writer.WriteLine(0, "vec2 %s(vec2 v, mat2 m) { return vec2(dot(m[0], v), dot(m[1], v)); }", m_matrixMulFunction);
        m_writer.WriteLine(0, "vec3 %s(mat3 m, vec3 v) { return m[0] * v.x + m[1] * v.y + m[2] * v.z; }", m_matrixMulFunction);
        m_writer.WriteLine(0, "vec3 %s(vec3 v, mat3 m) { return vec3(dot(m[0], v), dot(m[1], v), dot(m[2], v)); }", m_matrixMulFunction);
        m_writer.WriteLine(0, "vec4 %s(mat4 m, vec4 v) { return m[0] * v.x + m[1] * v.y + m[2] * v.z + m[3] * v.w; }", m_matrixMulFunction);
        m_writer.WriteLine(0, "vec4 %s(vec4 v, mat4 m) { return vec4(dot(m[0], v), dot(m[1], v), dot(m[2], v), dot(m[3], v)); }", m_matrixMulFunction);
    }

    // Output the special function used to emulate HLSL clip.
    if (m_tree->NeedsFunction("clip"))
    {
        const char* discard = m_target == Target_FragmentShader ? "discard" : "";
        m_writer.WriteLine(0, "void %s(float x) { if (x < 0.0) %s;  }", m_clipFunction, discard);
        m_writer.WriteLine(0, "void %s(vec2  x) { if (any(lessThan(x, vec2(0.0, 0.0)))) %s;  }", m_clipFunction, discard);
        m_writer.WriteLine(0, "void %s(vec3  x) { if (any(lessThan(x, vec3(0.0, 0.0, 0.0)))) %s;  }", m_clipFunction, discard);
        m_writer.WriteLine(0, "void %s(vec4  x) { if (any(lessThan(x, vec4(0.0, 0.0, 0.0, 0.0)))) %s;  }", m_clipFunction, discard);
    }

    // Output the special function used to emulate tex2Dlod.
    if (m_tree->NeedsFunction("tex2Dlod"))
    {
        const char* function = "textureLod";

        if (m_versionLegacy)
        {
            m_writer.WriteLine(0, "#extension GL_ARB_shader_texture_lod : require");
            function = "texture2DLod";
        }
        else if (m_version == Version_100_ES)
        {
            m_writer.WriteLine(0, "#extension GL_EXT_shader_texture_lod : require");
            function = "texture2DLodEXT";
        }

        m_writer.WriteLine(0, "vec4 %s(sampler2D samp, vec4 texCoord) { return %s(samp, texCoord.xy, texCoord.w);  }", m_tex2DlodFunction, function);
    }

    // Output the special function used to emulate tex2Dgrad.
    if (m_tree->NeedsFunction("tex2Dgrad"))
    {
        const char* function = "textureGrad";

        if (m_versionLegacy)
        {
            m_writer.WriteLine(0, "#extension GL_ARB_shader_texture_lod : require");
            function = "texture2DGradARB";
        }
        else if (m_version == Version_100_ES)
        {
            m_writer.WriteLine(0, "#extension GL_EXT_shader_texture_lod : require");
            function = "texture2DGradEXT";
        }

        m_writer.WriteLine(0, "vec4 %s(sampler2D samp, vec2 texCoord, vec2 dx, vec2 dy) { return %s(samp, texCoord, dx, dy);  }", m_tex2DgradFunction, function);
    }

    // Output the special function used to emulate tex2Dbias.
    if (m_tree->NeedsFunction("tex2Dbias"))
    {
        if (target == Target_FragmentShader)
        {
            m_writer.WriteLine(0, "vec4 %s(sampler2D samp, vec4 texCoord) { return %s(samp, texCoord.xy, texCoord.w);  }", m_tex2DbiasFunction, m_versionLegacy ? "texture2D" : "texture" );
        }
        else
        {
            // Bias value is not supported in vertex shader.
            m_writer.WriteLine(0, "vec4 %s(sampler2D samp, vec4 texCoord) { return texture(samp, texCoord.xy);  }", m_tex2DbiasFunction );
        }
    }

    // Output the special function used to emulate tex2DMSfetch.
    if (m_tree->NeedsFunction("tex2DMSfetch"))
    {
        m_writer.WriteLine(0, "vec4 tex2DMSfetch(sampler2DMS samp, ivec2 texCoord, int sample) {");
        m_writer.WriteLine(1, "return texelFetch(samp, texCoord, sample);");
        m_writer.WriteLine(0, "}");
    }

    // Output the special function used to emulate tex3Dlod.
    if (m_tree->NeedsFunction("tex3Dlod"))
    {
        m_writer.WriteLine(0, "vec4 %s(sampler3D samp, vec4 texCoord) { return %s(samp, texCoord.xyz, texCoord.w);  }", m_tex3DlodFunction, m_versionLegacy ? "texture3D" : "texture" );
    }

    // Output the special function used to emulate texCUBEbias.
    if (m_tree->NeedsFunction("texCUBEbias"))
    {
        if (target == Target_FragmentShader)
        {
            m_writer.WriteLine(0, "vec4 %s(samplerCube samp, vec4 texCoord) { return %s(samp, texCoord.xyz, texCoord.w);  }", m_texCUBEbiasFunction, m_versionLegacy ? "textureCube" : "texture" );
        }
        else
        {
            // Bias value is not supported in vertex shader.
            m_writer.WriteLine(0, "vec4 %s(samplerCube samp, vec4 texCoord) { return texture(samp, texCoord.xyz);  }", m_texCUBEbiasFunction );
        }
    }

	// Output the special function used to emulate texCUBElod
	if (m_tree->NeedsFunction("texCUBElod"))
	{
        const char* function = "textureLod";

        if (m_version == Version_110 || m_version == Version_120)
        {
            m_writer.WriteLine(0, "#extension GL_ARB_shader_texture_lod : require");
            function = "textureCubeLod";
        }
        else if (m_version == Version_100_ES)
        {
            m_writer.WriteLine(0, "#extension GL_EXT_shader_texture_lod : require");
            function = "textureCubeLodEXT";
        }

		m_writer.WriteLine( 0, "vec4 %s(samplerCube samp, vec4 texCoord) { return %s(samp, texCoord.xyz, texCoord.w);  }", m_texCUBElodFunction, function);
	}

    // Writes the overloads of a function with one or two outputs. These can have another size or type than the input, for
    // example "float w; float3 f = modf(x, w);": then only the first component is stored, or one value in all components.
    auto const outputOverloads = [this](const char* function, const char* returnType, int numOutputs) {
        static const char* const names[] = {"o1", "o2"};
        for (int size = 1; size <= 4; ++size)
        {
            std::string const type = size > 1 ? "vec" + std::to_string(size) : "float";
            for (int outputSize = 1; outputSize <= 4; ++outputSize)
            {
                for (bool isInteger : {false, true})
                {
                    if (outputSize == size && !isInteger)
                    {
                        // This is the function doing the calculation.
                        continue;
                    }
                    std::string const outputType = outputSize > 1 ? (isInteger ? "ivec" : "vec") + std::to_string(outputSize) : isInteger ? "int" : "float";
                    std::string parameters;
                    std::string variables;
                    std::string arguments;
                    std::string assignments;
                    for (int output = 0; output < numOutputs; ++output)
                    {
                        std::string const name = names[output];
                        parameters += ", out " + outputType + " " + name;
                        variables += type + " v" + name + "; ";
                        arguments += ", v" + name;
                        assignments += name + " = " + outputType + "(v" + name;
                        for (int i = size; size > 1 && i < outputSize; ++i)
                        {
                            assignments += ", 0";
                        }
                        assignments += "); ";
                    }
                    bool const hasResult = returnType == NULL;
                    m_writer.WriteLine(0, "%s %s(%s x%s) { %s%s%s(x%s); %s%s}", hasResult ? type.c_str() : returnType, function, type.c_str(), parameters.c_str(),
                                       variables.c_str(), hasResult ? (type + " result = ").c_str() : "", function, arguments.c_str(), assignments.c_str(),
                                       hasResult ? "return result; " : "");
                }
            }
        }
    };

    if (m_tree->NeedsFunction("modf"))
    {
        for (int size = 1; size <= 4; ++size)
        {
            // trunc() is not available in all versions.
            std::string const type = size > 1 ? "vec" + std::to_string(size) : "float";
            m_writer.WriteLine(0, "%s %s(%s x, out %s ip) { ip = sign(x) * floor(abs(x)); return x - ip; }", type.c_str(), m_modfFunction, type.c_str(), type.c_str());
        }
        outputOverloads(m_modfFunction, NULL, 1);
    }
    if (m_tree->NeedsFunction("frexp"))
    {
        // Same calculation as in shader model 3: the mantissa is above 0.5 and up to 1.
        m_writer.WriteLine(0, "float %s(float x, out float e) { e = (x == 0.0) ? 0.0 : ceil(log2(abs(x))); return x / exp2(e); }", m_frexpFunction);
        m_writer.WriteLine(0, "vec2 %s(vec2 x, out vec2 e) { return vec2(%s(x.x, e.x), %s(x.y, e.y)); }", m_frexpFunction, m_frexpFunction, m_frexpFunction);
        m_writer.WriteLine(0, "vec3 %s(vec3 x, out vec3 e) { return vec3(%s(x.x, e.x), %s(x.y, e.y), %s(x.z, e.z)); }", m_frexpFunction, m_frexpFunction, m_frexpFunction, m_frexpFunction);
        m_writer.WriteLine(0, "vec4 %s(vec4 x, out vec4 e) { return vec4(%s(x.x, e.x), %s(x.y, e.y), %s(x.z, e.z), %s(x.w, e.w)); }", m_frexpFunction, m_frexpFunction, m_frexpFunction, m_frexpFunction, m_frexpFunction);
        outputOverloads(m_frexpFunction, NULL, 1);
    }
    if (m_tree->NeedsFunction("atan2"))
    {
        // The result is 0 if both are 0. In GLSL, it is undefined.
        m_writer.WriteLine(0, "float %s(float y, float x) { return (x == 0.0 && y == 0.0) ? 0.0 : atan(y, x); }", m_atan2Function);
        m_writer.WriteLine(0, "vec2 %s(vec2 y, vec2 x) { return vec2(%s(y.x, x.x), %s(y.y, x.y)); }", m_atan2Function, m_atan2Function, m_atan2Function);
        m_writer.WriteLine(0, "vec3 %s(vec3 y, vec3 x) { return vec3(%s(y.x, x.x), %s(y.y, x.y), %s(y.z, x.z)); }", m_atan2Function, m_atan2Function, m_atan2Function, m_atan2Function);
        m_writer.WriteLine(0, "vec4 %s(vec4 y, vec4 x) { return vec4(%s(y.x, x.x), %s(y.y, x.y), %s(y.z, x.z), %s(y.w, x.w)); }", m_atan2Function, m_atan2Function, m_atan2Function, m_atan2Function, m_atan2Function);
    }
    if (m_tree->NeedsFunction("acos"))
    {
        /* The shader model 3 implementation of acos and asin extends beyond the [-1,1]
         * range: the Direct3D 9 compiler replaces both with a polynomial, and the square
         * root in it ignores the sign. This uses the same polynomial outside of [-1,1].
         *
         * We also implement this as a separate function because we need to evaluate the
         * argument multiple times. If the argument expression involves side-effects
         * (such as post-increment or -decrement) the result would not be what we expect
         * if we evaluated this equation as a macro in OutputExpression.
         */
        m_writer.WriteLine(0, "float %s(float x) { if (abs(x) <= 1.0) { return acos(x); } float a = abs(x); float r = sqrt(a - 1.0) * (((-0.0187293 * a + 0.0742610) * a - 0.2121144) * a + 1.5707288); return (x < 0.0) ? 3.14159265 - r : r; }", m_acosFunction);
        m_writer.WriteLine(0, "vec2 %s(vec2 x) { vec2 ret; ret.x = %s(x.x); ret.y = %s(x.y); return ret; }", m_acosFunction, m_acosFunction, m_acosFunction);
        m_writer.WriteLine(0, "vec3 %s(vec3 x) { vec3 ret; ret.x = %s(x.x); ret.y = %s(x.y); ret.z = %s(x.z); return ret; }", m_acosFunction, m_acosFunction, m_acosFunction, m_acosFunction);
        m_writer.WriteLine(0, "vec4 %s(vec4 x) { vec4 ret; ret.x = %s(x.x); ret.y = %s(x.y); ret.z = %s(x.z); ret.w = %s(x.w); return ret; }", m_acosFunction, m_acosFunction, m_acosFunction, m_acosFunction, m_acosFunction);
    }
    if (m_tree->NeedsFunction("asin"))
    {
        m_writer.WriteLine(0, "float %s(float x) { if (abs(x) <= 1.0) { return asin(x); } float a = abs(x); float r = sqrt(a - 1.0) * (((-0.0187293 * a + 0.0742610) * a - 0.2121144) * a + 1.5707288); return (x < 0.0) ? r - 1.57079633 : 1.57079633 - r; }", m_asinFunction);
        m_writer.WriteLine(0, "vec2 %s(vec2 x) { vec2 ret; ret.x = %s(x.x); ret.y = %s(x.y); return ret; }", m_asinFunction, m_asinFunction, m_asinFunction);
        m_writer.WriteLine(0, "vec3 %s(vec3 x) { vec3 ret; ret.x = %s(x.x); ret.y = %s(x.y); ret.z = %s(x.z); return ret; }", m_asinFunction, m_asinFunction, m_asinFunction, m_asinFunction);
        m_writer.WriteLine(0, "vec4 %s(vec4 x) { vec4 ret; ret.x = %s(x.x); ret.y = %s(x.y); ret.z = %s(x.z); ret.w = %s(x.w); return ret; }", m_asinFunction, m_asinFunction, m_asinFunction, m_asinFunction, m_asinFunction);
    }

    // The result of fmod() and % has the sign of the first operand, calculated the way shader model 3 does.
    m_writer.WriteLine(0, "float %s(float x, float y) { if (y == 0.0) { return 0.0; } float q = x / y; float f = fract(abs(q)) * y; return (q < 0.0) ? -f : f; }", m_fmodFunction);
    m_writer.WriteLine(0, "vec2 %s(vec2 x, vec2 y) { return vec2(%s(x.x, y.x), %s(x.y, y.y)); }", m_fmodFunction, m_fmodFunction, m_fmodFunction);
    m_writer.WriteLine(0, "vec3 %s(vec3 x, vec3 y) { return vec3(%s(x.x, y.x), %s(x.y, y.y), %s(x.z, y.z)); }", m_fmodFunction, m_fmodFunction, m_fmodFunction, m_fmodFunction);
    m_writer.WriteLine(0, "vec4 %s(vec4 x, vec4 y) { return vec4(%s(x.x, y.x), %s(x.y, y.y), %s(x.z, y.z), %s(x.w, y.w)); }", m_fmodFunction, m_fmodFunction, m_fmodFunction, m_fmodFunction, m_fmodFunction);

    if (m_options.flags & Flag_AlternateNanPropagation) {
        /* Implement alternate functions that propagate NaNs like shader model 3 and DX9. */
        // In HLSL, int * int is an int, and the generated code uses the result as one. Integers have no NaN,
        // so a plain multiplication is enough. Returning a float here breaks GLSL ES, which has no implicit
        // conversions between int and float.
        m_writer.WriteLine(0, "int %s(int x, int y) { return x * y; }", m_altMultFunction);
        m_writer.WriteLine(0, "ivec2 %s(ivec2 x, ivec2 y) { return x * y; }", m_altMultFunction);
        m_writer.WriteLine(0, "ivec3 %s(ivec3 x, ivec3 y) { return x * y; }", m_altMultFunction);
        m_writer.WriteLine(0, "ivec4 %s(ivec4 x, ivec4 y) { return x * y; }", m_altMultFunction);
        m_writer.WriteLine(0, "float %s(int i_x, float y) { float x=float(i_x); if (x == 0.0 || y == 0.0) { return 0.0; } else { return (x * y); } }", m_altMultFunction);
        m_writer.WriteLine(0, "float %s(float x, int i_y) { float y=float(i_y); if (x == 0.0 || y == 0.0) { return 0.0; } else { return (x * y); } }", m_altMultFunction);
        m_writer.WriteLine(0, "float %s(float x, float y) { if (x == 0.0 || y == 0.0) { return 0.0; } else { return (x * y); } }", m_altMultFunction);
        m_writer.WriteLine(0, "vec2 %s(vec2 x, vec2 y) { return vec2(%s(x.x, y.x), %s(x.y, y.y)); }", m_altMultFunction, m_altMultFunction, m_altMultFunction);
        m_writer.WriteLine(0, "vec3 %s(vec3 x, vec3 y) { return vec3(%s(x.x, y.x), %s(x.y, y.y), %s(x.z, y.z)); }", m_altMultFunction, m_altMultFunction, m_altMultFunction, m_altMultFunction);
        m_writer.WriteLine(0, "vec4 %s(vec4 x, vec4 y) { return vec4(%s(x.x, y.x), %s(x.y, y.y), %s(x.z, y.z), %s(x.w, y.w)); }", m_altMultFunction, m_altMultFunction, m_altMultFunction, m_altMultFunction, m_altMultFunction);

        /* Shader model 3 divides by multiplying with the reciprocal, so 0/0 is 0 and not NaN.
         * Dividing by zero returns a very large number instead of infinity, because GLSL's own
         * operations (matrix products, dot(), mix()) would turn "infinity * 0" into NaN again. */
        // The result is negative if only one value is, and this includes "-0".
        bool const hasBits = m_version == Version_330 || m_version == Version_300_ES;
        m_writer.WriteLine(0, "float %s(float x, float y) { return (x == 0.0) ? 0.0 : ((y == 0.0) ? x * %s : x / y); }", m_altDivFunction,
                           hasBits ? "((floatBitsToInt(y) < 0) ? -1.0e30 : 1.0e30)" : "1.0e30");
        /* If the divisor is a constant zero, Direct3D's compiler already replaces the result with 0. */
        m_writer.WriteLine(0, "float %s(float x, float y) { return (y == 0.0) ? 0.0 : x / y; }", m_constantDivFunction);
        /* normalize() is x * rsq(dot(x, x)), so a zero vector stays zero. */
        m_writer.WriteLine(0, "float %s(float x) { return sign(x); }", m_altNormalizeFunction);
        /* pow() is exp2(y * log2(x)), so an exponent of 0 always results in 1. */
        m_writer.WriteLine(0, "float %s(float x, float y) { return (y == 0.0) ? 1.0 : pow(x, y); }", m_altPowFunction);
        /* pow() with a constant exponent, see the function call below. */
        m_writer.WriteLine(0, "float %s(float x, float y) { return (x < 0.0) ? -%s(-x, y) : %s(x, y); }", m_oddPowFunction, m_altPowFunction, m_altPowFunction);
        m_writer.WriteLine(0, "float %s(float x, float y) { return (y == 1.0) ? x : %s(abs(x), y); }", m_vectorPowFunction, m_altPowFunction);
        const char* components[] = { "x", "y", "z", "w" };
        for (int size = 2; size <= 4; ++size)
        {
            std::string div;
            std::string constantDiv;
            std::string power;
            std::string oddPower;
            std::string vectorPower;
            for (int i = 0; i < size; ++i)
            {
                std::string const args = std::string(i > 0 ? ", " : "") + "%s(x." + components[i] + ", y." + components[i] + ")";
                std::string const divArgs = std::string(args).replace(args.find("%s"), 2, m_altDivFunction);
                std::string const powArgs = std::string(args).replace(args.find("%s"), 2, m_altPowFunction);
                div += divArgs;
                constantDiv += std::string(args).replace(args.find("%s"), 2, m_constantDivFunction);
                power += powArgs;
                oddPower += std::string(args).replace(args.find("%s"), 2, m_oddPowFunction);
                vectorPower += std::string(args).replace(args.find("%s"), 2, m_vectorPowFunction);
            }
            m_writer.WriteLine(0, "vec%d %s(vec%d x, vec%d y) { return vec%d(%s); }", size, m_altDivFunction, size, size, size, div.c_str());
            m_writer.WriteLine(0, "vec%d %s(vec%d x, vec%d y) { return vec%d(%s); }", size, m_constantDivFunction, size, size, size, constantDiv.c_str());
            m_writer.WriteLine(0, "vec%d %s(vec%d x, vec%d y) { return vec%d(%s); }", size, m_altPowFunction, size, size, size, power.c_str());
            m_writer.WriteLine(0, "vec%d %s(vec%d x, vec%d y) { return vec%d(%s); }", size, m_oddPowFunction, size, size, size, oddPower.c_str());
            m_writer.WriteLine(0, "vec%d %s(vec%d x, vec%d y) { return vec%d(%s); }", size, m_vectorPowFunction, size, size, size, vectorPower.c_str());
            m_writer.WriteLine(0, "vec%d %s(vec%d x) { float d = dot(x, x); return (d == 0.0) ? vec%d(0.0) : x * inversesqrt(d); }", size, m_altNormalizeFunction, size, size);
        }
    }

    m_writer.WriteLine(0, "vec2  %s(float x) { return  vec2(x, x); }", m_scalarSwizzle2Function);
    m_writer.WriteLine(0, "ivec2 %s(int   x) { return ivec2(x, x); }", m_scalarSwizzle2Function);

    m_writer.WriteLine(0, "vec3  %s(float x) { return  vec3(x, x, x); }", m_scalarSwizzle3Function);
    m_writer.WriteLine(0, "ivec3 %s(int   x) { return ivec3(x, x, x); }", m_scalarSwizzle3Function);

    m_writer.WriteLine(0, "vec4  %s(float x) { return  vec4(x, x, x, x); }", m_scalarSwizzle4Function);
    m_writer.WriteLine(0, "ivec4 %s(int   x) { return ivec4(x, x, x, x); }", m_scalarSwizzle4Function);

    if (!m_versionLegacy)
    {
        m_writer.WriteLine(0, "uvec2 %s(uint  x) { return uvec2(x, x); }", m_scalarSwizzle2Function);
        m_writer.WriteLine(0, "uvec3 %s(uint  x) { return uvec3(x, x, x); }", m_scalarSwizzle3Function);
        m_writer.WriteLine(0, "uvec4 %s(uint  x) { return uvec4(x, x, x, x); }", m_scalarSwizzle4Function);
    }

    if (m_tree->NeedsFunction("sincos"))
    {
        const char* floatTypes[] = { "float", "vec2", "vec3", "vec4" };
        for (int i = 0; i < 4; ++i)
        {
            m_writer.WriteLine(0, "void %s(%s x, out %s s, out %s c) { s = sin(x); c = cos(x); }", m_sinCosFunction,
                floatTypes[i], floatTypes[i], floatTypes[i]);
        }
        outputOverloads(m_sinCosFunction, "void", 2);
    }

	// special function to emulate ?: with bool{2,3,4} condition type
	m_writer.WriteLine( 0, "vec2 %s(bvec2 cond, vec2 trueExpr, vec2 falseExpr) { vec2 ret; ret.x = cond.x ? trueExpr.x : falseExpr.x; ret.y = cond.y ? trueExpr.y : falseExpr.y; return ret; }", m_bvecTernary );
	m_writer.WriteLine( 0, "vec3 %s(bvec3 cond, vec3 trueExpr, vec3 falseExpr) { vec3 ret; ret.x = cond.x ? trueExpr.x : falseExpr.x; ret.y = cond.y ? trueExpr.y : falseExpr.y; ret.z = cond.z ? trueExpr.z : falseExpr.z; return ret; }", m_bvecTernary );
	m_writer.WriteLine( 0, "vec4 %s(bvec4 cond, vec4 trueExpr, vec4 falseExpr) { vec4 ret; ret.x = cond.x ? trueExpr.x : falseExpr.x; ret.y = cond.y ? trueExpr.y : falseExpr.y; ret.z = cond.z ? trueExpr.z : falseExpr.z; ret.w = cond.w ? trueExpr.w : falseExpr.w; return ret; }", m_bvecTernary );

    m_tree->EnumerateMatrixCtorsNeeded(matrixCtors);
    for(matrixCtor & ctor : matrixCtors)
    {
        std::string id = GetTypeName(HLSLType(ctor.matrixType));
        id += "_from";
        for(HLSLBaseType argType : ctor.argumentTypes)
        {
            id += "_";
            id += GetTypeName(HLSLType(argType));
        }
        matrixCtorsId[ctor] = id;
    }

    OutputMatrixCtors();

    // Output the extension used for dFdx/dFdy in GLES2
    if (m_version == Version_100_ES && (m_tree->NeedsFunction("ddx") || m_tree->NeedsFunction("ddy")))
    {
        m_writer.WriteLine(0, "#extension GL_OES_standard_derivatives : require");
    }

    OutputAttributes(entryFunction);

    if (m_target == Target_FragmentShader)
    {
        if (!m_outputTargets)
            Error("Fragment shader must output a color");

        if (!m_versionLegacy)
            m_writer.WriteLine(0, "out vec4 rast_FragData[%d];", m_outputTargets);
    }

    OutputStatements(0, statement);
    OutputEntryCaller(entryFunction);

    m_tree = NULL;

    // The GLSL compilers don't check for this, so generate our own error message.
    if (target == Target_VertexShader && !m_outputPosition)
    {
        Error("Vertex shader must output a position");
    }

    return !m_error;

}

const char* GLSLGenerator::GetResult() const
{
    return m_writer.GetResult();
}

void GLSLGenerator::OutputExpressionList(HLSLExpression* expression, HLSLArgument* argument)
{
    int numExpressions = 0;
    while (expression != NULL)
    {
        if (numExpressions > 0)
        {
            m_writer.Write(", ");
        }

        HLSLType* expectedType = NULL;
        if (argument != NULL)
        {
            expectedType = &argument->type;
            argument = argument->nextArgument;
        }

        OutputExpression(expression, expectedType);
        expression = expression->nextExpression;
        ++numExpressions;
    }
}

const HLSLType* commonScalarType(const HLSLType& lhs, const HLSLType& rhs)
{
    if (!IsScalarType(lhs) || !IsScalarType(rhs))
        return NULL;

    if (lhs.baseType == HLSLBaseType_Float || rhs.baseType == HLSLBaseType_Float)
        return &kFloatType;

    if (lhs.baseType == HLSLBaseType_Uint || rhs.baseType == HLSLBaseType_Uint)
        return &kUintType;

    if (lhs.baseType == HLSLBaseType_Int || rhs.baseType == HLSLBaseType_Int)
        return &kIntType;

    if (lhs.baseType == HLSLBaseType_Bool || rhs.baseType == HLSLBaseType_Bool)
        return &kBoolType;

    return NULL;
}

// Both sides of a comparison with a vector need the same type in GLSL. As in HLSL, the longer vector is cut off, and
// whole numbers and truth values become the type of the other side.
HLSLType GetComparedVectorType(const HLSLType& lhs, const HLSLType& rhs, HLSLBinaryOp op)
{
    auto const& left = baseTypeDescriptions[lhs.baseType];
    auto const& right = baseTypeDescriptions[rhs.baseType];
    int size = left.numComponents < right.numComponents ? left.numComponents : right.numComponents;
    if (size == 1)
    {
        size = left.numComponents > right.numComponents ? left.numComponents : right.numComponents;
    }

    if (left.numDimensions > 1 || right.numDimensions > 1 || size == 0)
    {
        return lhs;
    }

    auto const isEither = [&left, &right](NumericType type) { return left.numericType == type || right.numericType == type; };
    HLSLBaseType scalar = HLSLBaseType_Bool;
    if (isEither(NumericType_Float))
    {
        scalar = HLSLBaseType_Float;
    }
    else if (isEither(NumericType_Uint))
    {
        scalar = HLSLBaseType_Uint;
    }
    else if (isEither(NumericType_Int) || (op != HLSLBinaryOp_Equal && op != HLSLBinaryOp_NotEqual))
    {
        scalar = HLSLBaseType_Int;
    }
    return HLSLType(static_cast<HLSLBaseType>(scalar + size - 1));
}

void GLSLGenerator::OutputExpression(HLSLExpression* expression, const HLSLType* dstType)
{

    bool cast = dstType != NULL && !GetCanImplicitCast(expression->expressionType, *dstType);
    if (cast && expression->nodeType == HLSLNodeType_CastingExpression &&
        static_cast<HLSLCastingExpression*>(expression)->type.baseType == dstType->baseType)
    {
        // No need to include a cast if the expression is already doing it.
        cast = false;
    }

    // In HLSL, a number sets all components of a matrix, and not only the diagonal.
    bool const fillsMatrix = cast && IsMatrixType(dstType->baseType) && IsScalarType(expression->expressionType);
    if (fillsMatrix)
    {
        m_writer.Write("(%s(0.0) + float(", GetTypeName(*dstType));
    }
    else if (cast)
    {
        OutputCast(*dstType);
        m_writer.Write("(");
    }

    HLSLBuffer* bufferAccess = (m_options.flags & Flag_EmulateConstantBuffer) ? GetBufferAccessExpression(expression) : 0;

    if (bufferAccess)
    {
        OutputBufferAccessExpression(bufferAccess, expression, expression->expressionType, 0);
    }
    else if (expression->nodeType == HLSLNodeType_IdentifierExpression)
    {
        HLSLIdentifierExpression* identifierExpression = static_cast<HLSLIdentifierExpression*>(expression);
        // A variable can have the name of a function, such as "sincos".
        m_writer.Write("%s", GetSafeIdentifierName(identifierExpression->name));
    }
    else if (expression->nodeType == HLSLNodeType_ConstructorExpression)
    {
        HLSLConstructorExpression* constructorExpression = static_cast<HLSLConstructorExpression*>(expression);

        bool matrixCtorNeeded = false;
        if (IsMatrixType(constructorExpression->type.baseType))
        {
            matrixCtor ctor = matrixCtorBuilder(constructorExpression->type, constructorExpression->argument);
            if (std::find(matrixCtors.cbegin(), matrixCtors.cend(), ctor) != matrixCtors.cend())
            {
                matrixCtorNeeded = true;
            }
        }

        if (matrixCtorNeeded)
        {
            // Matrix contructors needs to be adapted since GLSL access a matrix as m[c][r] while HLSL is m[r][c]
            matrixCtor ctor = matrixCtorBuilder(constructorExpression->type, constructorExpression->argument);
            m_writer.Write("%s(", matrixCtorsId[ctor].c_str());
            OutputExpressionList(constructorExpression->argument);
            m_writer.Write(")");
        }
        else
        {
            m_writer.Write("%s(", GetTypeName(constructorExpression->type));
            OutputExpressionList(constructorExpression->argument);
            m_writer.Write(")");
        }
    }
    else if (expression->nodeType == HLSLNodeType_CastingExpression)
    {
        HLSLCastingExpression* castingExpression = static_cast<HLSLCastingExpression*>(expression);
        OutputCast(castingExpression->type);
        m_writer.Write("(");
        OutputExpression(castingExpression->expression);
        m_writer.Write(")");
    }
    else if (expression->nodeType == HLSLNodeType_LiteralExpression)
    {
        HLSLLiteralExpression* literalExpression = static_cast<HLSLLiteralExpression*>(expression);
        switch (literalExpression->type)
        {
        case HLSLBaseType_Float:
            {
                // Don't use printf directly so that we don't use the system locale.
                char buffer[64];
                String_FormatFloat(buffer, sizeof(buffer), literalExpression->fValue);
                m_writer.Write("%s", buffer);
            }
            break;
        case HLSLBaseType_Int:
        case HLSLBaseType_Uint:
            m_writer.Write("%d", literalExpression->iValue);
            break;
        case HLSLBaseType_Bool:
            m_writer.Write("%s", literalExpression->bValue ? "true" : "false");
            break;
        default:
            ASSERT(0);
        }
    }
    else if (expression->nodeType == HLSLNodeType_UnaryExpression)
    {
        HLSLUnaryExpression* unaryExpression = static_cast<HLSLUnaryExpression*>(expression);
        const char* op = "?";
        bool pre = true;
        const HLSLType* dstType2 = NULL;
        switch (unaryExpression->unaryOp)
        {
        case HLSLUnaryOp_Negative:      op = "-";  break;
        case HLSLUnaryOp_Positive:      op = "+";  break;
        case HLSLUnaryOp_Not:           op = "!";  dstType2 = &unaryExpression->expressionType; break;
        case HLSLUnaryOp_PreIncrement:  op = "++"; break;
        case HLSLUnaryOp_PreDecrement:  op = "--"; break;
        case HLSLUnaryOp_PostIncrement: op = "++"; pre = false; break;
        case HLSLUnaryOp_PostDecrement: op = "--"; pre = false; break;
        case HLSLUnaryOp_BitNot:        op = "~";  break;
        }
        m_writer.Write("(");
        if (pre)
        {
            m_writer.Write("%s", op);
            OutputExpression(unaryExpression->expression, dstType2);
        }
        else
        {
            OutputExpression(unaryExpression->expression, dstType2);
            m_writer.Write("%s", op);
        }
        m_writer.Write(")");
    }
    else if (expression->nodeType == HLSLNodeType_BinaryExpression)
    {
        HLSLBinaryExpression* binaryExpression = static_cast<HLSLBinaryExpression*>(expression);
        const char* op = "?";
        const HLSLType* dstType1 = NULL;
        const HLSLType* dstType2 = NULL;

		//
		int divisor = 0;
		bool vectorExpression = IsVectorType( binaryExpression->expression1->expressionType ) || IsVectorType( binaryExpression->expression2->expressionType );
        if (binaryExpression->binaryOp == HLSLBinaryOp_Mod &&
            baseTypeDescriptions[binaryExpression->expressionType.baseType].numericType == NumericType_Float)
        {
            // HLSL permits floating-point remainder; GLSL's % only accepts integers.
            m_writer.Write("%s(", m_fmodFunction);
            OutputExpression(binaryExpression->expression1, &binaryExpression->expressionType);
            m_writer.Write(", ");
            OutputExpression(binaryExpression->expression2, &binaryExpression->expressionType);
            m_writer.Write(")");
        }
        else if ((binaryExpression->binaryOp == HLSLBinaryOp_Div || binaryExpression->binaryOp == HLSLBinaryOp_Mod) &&
                 baseTypeDescriptions[binaryExpression->expressionType.baseType].numericType == NumericType_Int &&
                 m_tree->GetExpressionValue(binaryExpression->expression2, divisor) && divisor == -1)
        {
            // The compiler of some graphics drivers crashes if the smallest number is divided by -1.
            m_writer.Write(binaryExpression->binaryOp == HLSLBinaryOp_Div ? "(-(" : "(0 * (");
            OutputExpression(binaryExpression->expression1, &binaryExpression->expressionType);
            m_writer.Write("))");
        }
        else if (IsAssignOp(binaryExpression->binaryOp) && binaryExpression->expression1->nodeType == HLSLNodeType_ArrayAccess &&
                 !static_cast<HLSLArrayAccess*>(binaryExpression->expression1)->array->expressionType.array &&
                 IsMatrixType(static_cast<HLSLArrayAccess*>(binaryExpression->expression1)->array->expressionType.baseType))
        {
            // The rows of a matrix are its columns in GLSL, so a row can't be assigned directly.
            HLSLArrayAccess* row = static_cast<HLSLArrayAccess*>(binaryExpression->expression1);
            const HLSLType intType(HLSLBaseType_Int);
            m_writer.Write("%s(", m_setMatrixRowFunction);
            OutputExpression(row->array);
            m_writer.Write(", ");
            OutputExpression(row->index, &intType);
            m_writer.Write(", ");
            if (binaryExpression->binaryOp != HLSLBinaryOp_Assign)
            {
                OutputExpression(row);
                m_writer.Write(binaryExpression->binaryOp == HLSLBinaryOp_AddAssign   ? " + "
                               : binaryExpression->binaryOp == HLSLBinaryOp_SubAssign ? " - "
                               : binaryExpression->binaryOp == HLSLBinaryOp_MulAssign ? " * "
                                                                                      : " / ");
            }
            OutputExpression(binaryExpression->expression2, &row->expressionType);
            m_writer.Write(")");
        }
        else if( vectorExpression && IsCompareOp( binaryExpression->binaryOp ))
		{
			switch (binaryExpression->binaryOp)
			{
			case HLSLBinaryOp_Less:         m_writer.Write("lessThan(");			break;
			case HLSLBinaryOp_Greater:      m_writer.Write("greaterThan(");			break;
			case HLSLBinaryOp_LessEqual:    m_writer.Write("lessThanEqual(");		break;
			case HLSLBinaryOp_GreaterEqual: m_writer.Write("greaterThanEqual(");	break;
			case HLSLBinaryOp_Equal:        m_writer.Write("equal(");				break;
			case HLSLBinaryOp_NotEqual:     m_writer.Write("notEqual(");			break;
			default:
				ASSERT(0); // is so, check isCompareOp
			}

			HLSLType const comparedType = GetComparedVectorType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType, binaryExpression->binaryOp);

			OutputExpression(binaryExpression->expression1, &comparedType);
			m_writer.Write(", ");
			OutputExpression(binaryExpression->expression2, &comparedType);
			m_writer.Write(")");
		}
		else
		{
			switch (binaryExpression->binaryOp)
			{
			case HLSLBinaryOp_Add:          op = " + "; dstType1 = dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_Sub:          op = " - "; dstType1 = dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_Mul:          op = " * "; dstType1 = dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_Div:          op = " / "; dstType1 = dstType2 = &binaryExpression->expressionType; break;
            case HLSLBinaryOp_Mod:          op = " % "; dstType1 = dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_Less:         op = " < "; dstType1 = dstType2 = commonScalarType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType); break;
			case HLSLBinaryOp_Greater:      op = " > "; dstType1 = dstType2 = commonScalarType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType); break;
			case HLSLBinaryOp_LessEqual:    op = " <= "; dstType1 = dstType2 = commonScalarType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType); break;
			case HLSLBinaryOp_GreaterEqual: op = " >= "; dstType1 = dstType2 = commonScalarType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType); break;
			case HLSLBinaryOp_Equal:        op = " == "; dstType1 = dstType2 = commonScalarType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType); break;
			case HLSLBinaryOp_NotEqual:     op = " != "; dstType1 = dstType2 = commonScalarType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType); break;
			case HLSLBinaryOp_Assign:       op = " = ";  dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_AddAssign:    op = " += "; dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_SubAssign:    op = " -= "; dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_MulAssign:    op = " *= "; dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_DivAssign:    op = " /= "; dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_Comma:        op = ", "; break;
			case HLSLBinaryOp_And:          op = " && "; dstType1 = dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_Or:           op = " || "; dstType1 = dstType2 = &binaryExpression->expressionType; break;
			case HLSLBinaryOp_BitAnd:       op = " & "; dstType1 = dstType2 = commonScalarType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType); break;
			case HLSLBinaryOp_BitOr:        op = " | "; dstType1 = dstType2 = commonScalarType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType); break;
			case HLSLBinaryOp_BitXor:       op = " ^ "; dstType1 = dstType2 = commonScalarType(binaryExpression->expression1->expressionType, binaryExpression->expression2->expressionType); break;
			default:
				ASSERT(0);
			}
            if ((m_version == Version_110 || m_version == Version_120 || m_version == Version_100_ES) && binaryExpression->binaryOp == HLSLBinaryOp_Mod) {
                // Legacy GLSL has no integer %, so use a component-wise float fallback.
                HLSLType floatType(static_cast<HLSLBaseType>(HLSLBaseType_Float +
                    baseTypeDescriptions[binaryExpression->expressionType.baseType].numComponents - 1));
                m_writer.Write("%s(mod(", GetTypeName(binaryExpression->expressionType));
                OutputExpression(binaryExpression->expression1, &floatType);
                m_writer.Write(", ");
                OutputExpression(binaryExpression->expression2, &floatType);
                m_writer.Write("))");
            } else {
                bool handled = false;
                if (IsMatrixType(binaryExpression->expressionType.baseType) &&
                    (binaryExpression->binaryOp == HLSLBinaryOp_Mul ||
                     (binaryExpression->binaryOp == HLSLBinaryOp_MulAssign && IsSimpleLValue(binaryExpression->expression1)))) {
                    // In HLSL, * multiplies the single components. GLSL calculates the matrix product, which is mul() in HLSL.
                    bool const isAssignment = binaryExpression->binaryOp == HLSLBinaryOp_MulAssign;
                    m_writer.Write("(");
                    if (isAssignment) {
                        OutputExpression(binaryExpression->expression1);
                        m_writer.Write(" = ");
                    }
                    m_writer.Write("matrixCompMult(");
                    OutputExpression(binaryExpression->expression1, &binaryExpression->expressionType);
                    m_writer.Write(", ");
                    OutputExpression(binaryExpression->expression2, &binaryExpression->expressionType);
                    m_writer.Write("))");
                    handled = true;
                }
                else if (m_options.flags & Flag_AlternateNanPropagation) {
                    // Integers have no NaN, and the size of an array can't be calculated by a function.
                    if (binaryExpression->binaryOp == HLSLBinaryOp_Mul && IsFloatVectorOrScalar(binaryExpression->expressionType) &&
                        (IsNonZeroConstant(m_tree, binaryExpression->expression1) || IsNonZeroConstant(m_tree, binaryExpression->expression2))) {
                        // Can't be "0 * infinity", and a plain multiplication keeps the sign of a zero.
                    }
                    else if (binaryExpression->binaryOp == HLSLBinaryOp_Mul &&
                        !(binaryExpression->expressionType.baseType >= HLSLBaseType_Int && binaryExpression->expressionType.baseType <= HLSLBaseType_Int4)) {
                        // Punt to function that does not follow IEEE 754 NaN propagation rules
                        m_writer.Write("%s(", m_altMultFunction);
                        OutputExpression(binaryExpression->expression1, dstType1);
                        m_writer.Write(",");
                        OutputExpression(binaryExpression->expression2, dstType2);
                        m_writer.Write(")");
                        handled = true;
                    }
                    else if (binaryExpression->binaryOp == HLSLBinaryOp_Div &&
                             IsFloatVectorOrScalar(binaryExpression->expressionType) &&
                             !IsNonZeroLiteral(binaryExpression->expression2)) {
                        m_writer.Write("%s(", IsConstantValue(binaryExpression->expression2) ? m_constantDivFunction : m_altDivFunction);
                        OutputExpression(binaryExpression->expression1, dstType1);
                        m_writer.Write(", ");
                        OutputExpression(binaryExpression->expression2, dstType2);
                        m_writer.Write(")");
                        handled = true;
                    }
                    else if ((binaryExpression->binaryOp == HLSLBinaryOp_MulAssign ||
                              binaryExpression->binaryOp == HLSLBinaryOp_DivAssign) &&
                             IsFloatVectorOrScalar(binaryExpression->expressionType) &&
                             IsFloatVectorOrScalar(binaryExpression->expression1->expressionType) &&
                             IsSimpleLValue(binaryExpression->expression1)) {
                        m_writer.Write("(");
                        OutputExpression(binaryExpression->expression1);
                        m_writer.Write(" = %s(", binaryExpression->binaryOp == HLSLBinaryOp_MulAssign      ? m_altMultFunction
                                                 : IsConstantValue(binaryExpression->expression2) ? m_constantDivFunction
                                                                                                  : m_altDivFunction);
                        OutputExpression(binaryExpression->expression1);
                        m_writer.Write(", ");
                        OutputExpression(binaryExpression->expression2, dstType2);
                        m_writer.Write("))");
                        handled = true;
                    }
                }

                if (!handled) {
                    m_writer.Write("(");
                    OutputExpression(binaryExpression->expression1, dstType1);
                    m_writer.Write("%s", op);
                    OutputExpression(binaryExpression->expression2, dstType2);
                    m_writer.Write(")");
                }
            }
		}
    }
    else if (expression->nodeType == HLSLNodeType_ConditionalExpression)
    {
        HLSLConditionalExpression* conditionalExpression = static_cast<HLSLConditionalExpression*>(expression);
		if( IsVectorType( conditionalExpression->condition->expressionType ) )
		{
			m_writer.Write( "%s", m_bvecTernary );
			m_writer.Write( "( " );
			OutputExpression( conditionalExpression->condition );
			m_writer.Write( ", " );
			OutputExpression( conditionalExpression->trueExpression, &conditionalExpression->expressionType );
			m_writer.Write( ", " );
			OutputExpression( conditionalExpression->falseExpression, &conditionalExpression->expressionType  );
			m_writer.Write( " )" );
		}
		else
		{
			m_writer.Write( "((" );
			OutputExpression( conditionalExpression->condition, &kBoolType );
			m_writer.Write( ")?(" );
			// Both values need the same type, even if the shader mixes a single value with a vector.
			const HLSLType* valueType = dstType != NULL || IsScalarType( conditionalExpression->expressionType ) ||
			                            conditionalExpression->trueExpression->expressionType.baseType == conditionalExpression->falseExpression->expressionType.baseType
			                            ? dstType : &conditionalExpression->expressionType;
			OutputExpression( conditionalExpression->trueExpression, valueType );
			m_writer.Write( "):(" );
			OutputExpression( conditionalExpression->falseExpression, valueType );
			m_writer.Write( "))" );
		}
    }
    else if (expression->nodeType == HLSLNodeType_MemberAccess)
    {

        HLSLMemberAccess* memberAccess = static_cast<HLSLMemberAccess*>(expression);

        if (memberAccess->object->expressionType.baseType == HLSLBaseType_Float ||
            memberAccess->object->expressionType.baseType == HLSLBaseType_Int   ||
            memberAccess->object->expressionType.baseType == HLSLBaseType_Uint)
        {
            // Handle swizzling on scalar values.
            size_t swizzleLength = strlen(memberAccess->field);
            if (swizzleLength == 2)
            {
                m_writer.Write("%s", m_scalarSwizzle2Function);
            }
            else if (swizzleLength == 3)
            {
                m_writer.Write("%s", m_scalarSwizzle3Function);
            }
            else if (swizzleLength == 4)
            {
                m_writer.Write("%s", m_scalarSwizzle4Function);
            }
            m_writer.Write("(");
            OutputExpression(memberAccess->object);
            m_writer.Write(")");
        }
        else if (memberAccess->object->expressionType.baseType == HLSLBaseType_Bool)
        {
            size_t const components = strlen(memberAccess->field);
            m_writer.Write("%s(", components == 2 ? "bvec2" : components == 3 ? "bvec3" : components == 4 ? "bvec4" : "");
            OutputExpression(memberAccess->object);
            m_writer.Write(")");
        }
        else
        {
            m_writer.Write("(");
            OutputExpression(memberAccess->object);
            m_writer.Write(")");

            if( IsMatrixType(memberAccess->object->expressionType.baseType))
            {
                // Handle HLSL matrix "swizzling".
                // TODO: Properly handle multiple element selection such as _m00_m12
                const char* n = memberAccess->field;
                while (n[0] != 0)
                {
                    if ( n[0] != '_' )
                    {
                        ASSERT(0);
                        break;
                    }
                    ++n;
                    char base = '1';
                    if (n[0] == 'm')
                    {
                        base = '0';
                        ++n;
                    }
                    if (isdigit(n[0]) && isdigit(n[1]) )
                    {
                        m_writer.Write("[%d][%d]", n[1] - base, n[0] - base);
                        n += 2;
                    }
                    else
                    {
                        ASSERT(0);
                        break;
                    }
                }
            }
            else
            {
                m_writer.Write(".%s", memberAccess->field);
            }

        }

    }
    else if (expression->nodeType == HLSLNodeType_ArrayAccess)
    {
        HLSLArrayAccess* arrayAccess = static_cast<HLSLArrayAccess*>(expression);

        if (!arrayAccess->array->expressionType.array &&
            IsMatrixType(arrayAccess->array->expressionType.baseType) )
        {
            // GLSL access a matrix as m[c][r] while HLSL is m[r][c], so use our
            // special row access function to convert.
            m_writer.Write("%s(", m_matrixRowFunction);
            OutputExpression(arrayAccess->array);
            m_writer.Write(",");
            OutputExpression(arrayAccess->index);
            m_writer.Write(")");
        }
        else
        {
            // Array subscript operator in GLSL requires an explicit int parameter
            const HLSLType& intType = HLSLType(HLSLBaseType_Int);
            OutputExpression(arrayAccess->array);
            m_writer.Write("[");
            OutputExpression(arrayAccess->index, &intType);
            m_writer.Write("]");
        }

    }
    else if (expression->nodeType == HLSLNodeType_FunctionCall)
    {
        HLSLFunctionCall* functionCall = static_cast<HLSLFunctionCall*>(expression);

        // Handle intrinsic funtions that are different between HLSL and GLSL.
        bool handled = false;
        const char* functionName = functionCall->function->name;

        if (functionCall->function->hidesIntrinsic)
        {
            // Defined in the shader, so the built-in function isn't meant.
            m_writer.Write("%s(", GetFunctionName(functionCall->function));
            OutputExpressionList(functionCall->argument, functionCall->function->argument);
            m_writer.Write(")");
            handled = true;
        }
        else if ((String_Equal(functionName, "tex2D") || String_Equal(functionName, "tex3D")) && functionCall->function->numArguments == 4)
        {
            m_writer.Write(m_versionLegacy ? "textureGradARB(" : "textureGrad(");
            OutputExpressionList(functionCall->argument, functionCall->function->argument);
            m_writer.Write(")");
            handled = true;
        }
        else if (String_Equal(functionName, "tex3D") && functionCall->argument->expressionType.baseType == HLSLBaseType_Sampler2D)
        {
            // A flat image ignores the depth.
            HLSLType const coordinateType(HLSLBaseType_Float3);
            OutputIdentifier("tex2D");
            m_writer.Write("(");
            OutputExpression(functionCall->argument);
            m_writer.Write(", (");
            OutputExpression(functionCall->argument->nextExpression, &coordinateType);
            m_writer.Write(").xy)");
            handled = true;
        }
        else if (String_Equal(functionName, "mul"))
        {
            HLSLExpression* argument[2];
            if (GetFunctionArguments(functionCall, argument, 2) != 2)
            {
                Error("mul expects 2 arguments");
                return;
            }

            const HLSLType& type0 = functionCall->function->argument->type;
            const HLSLType& type1 = functionCall->function->argument->nextArgument->type;

            if (IsVectorType(type0.baseType) && IsVectorType(type1.baseType))
            {
                m_writer.Write("dot((");
                OutputExpression(argument[0], &type0);
                m_writer.Write("),(");
                OutputExpression(argument[1], &type1);
                m_writer.Write("))");
            }
            else
            {
                m_writer.Write("((");
                OutputExpression(argument[0], &type0);
                m_writer.Write(")*(");
                OutputExpression(argument[1], &type1);
                m_writer.Write("))");
            }

            handled = true;
        }
        else if (String_Equal(functionName, "any") || String_Equal(functionName, "all"))
        {
            HLSLExpression* argument[1];
            if (GetFunctionArguments(functionCall, argument, 1) != 1)
            {
                Error("%s expects 1 argument", functionName);
                return;
            }

            // GLSL's any() and all() only take boolean vectors, while HLSL also accepts scalars and
            // numeric vectors, testing each component for being non-zero.
            const char* boolVectorCast = NULL;
            switch (argument[0]->expressionType.baseType)
            {
            case HLSLBaseType_Bool:
                m_writer.Write("(");
                OutputExpression(argument[0]);
                m_writer.Write(")");
                handled = true;
                break;

            case HLSLBaseType_Float:
            case HLSLBaseType_Int:
            case HLSLBaseType_Uint:
                m_writer.Write("bool(");
                OutputExpression(argument[0]);
                m_writer.Write(")");
                handled = true;
                break;

            case HLSLBaseType_Bool2:
            case HLSLBaseType_Bool3:
            case HLSLBaseType_Bool4:
                boolVectorCast = "";
                break;

            case HLSLBaseType_Float2:
            case HLSLBaseType_Int2:
            case HLSLBaseType_Uint2:
                boolVectorCast = "bvec2";
                break;

            case HLSLBaseType_Float3:
            case HLSLBaseType_Int3:
            case HLSLBaseType_Uint3:
                boolVectorCast = "bvec3";
                break;

            case HLSLBaseType_Float4:
            case HLSLBaseType_Int4:
            case HLSLBaseType_Uint4:
                boolVectorCast = "bvec4";
                break;

            default:
                // Matrices etc. are written as-is.
                break;
            }

            if (boolVectorCast != NULL)
            {
                m_writer.Write("%s(%s(", functionName, boolVectorCast);
                OutputExpression(argument[0]);
                m_writer.Write("))");
                handled = true;
            }
        }
        else if (String_Equal(functionName, "saturate"))
        {
            HLSLExpression* argument[1];
            if (GetFunctionArguments(functionCall, argument, 1) != 1)
            {
                Error("saturate expects 1 argument");
                return;
            }
            m_writer.Write("clamp(");
            HLSLBaseType baseType = argument[0]->expressionType.baseType;
            if (baseType >= HLSLBaseType_Bool && baseType <= HLSLBaseType_Bool4)
            {
                // HLSL converts booleans to float, GLSL's clamp() has no boolean overload.
                const HLSLType floatType(HLSLBaseType(HLSLBaseType_Float + (baseType - HLSLBaseType_Bool)));
                OutputExpression(argument[0], &floatType);
                baseType = floatType.baseType;
            }
            else
            {
                OutputExpression(argument[0]);
            }
            switch (baseType) {
            case HLSLBaseType_Float:
            case HLSLBaseType_Float2:
            case HLSLBaseType_Float3:
            case HLSLBaseType_Float4:
                m_writer.Write(", 0.0, 1.0)");
                break;

            case HLSLBaseType_Int:
            case HLSLBaseType_Int2:
            case HLSLBaseType_Int3:
            case HLSLBaseType_Int4:
            case HLSLBaseType_Uint:
            case HLSLBaseType_Uint2:
            case HLSLBaseType_Uint3:
            case HLSLBaseType_Uint4:
                m_writer.Write(", 0, 1)");
                break;

            default:
                Error("saturate unhandled type: %s", GetTypeName(argument[0]->expressionType));
                break;
            }
            handled = true;
        }
        else if (String_Equal(functionName, "round"))
        {
            // Direct3D 9 always rounds halves up. In GLSL, this depends on the graphics driver.
            m_writer.Write("floor((");
            OutputExpressionList(functionCall->argument, functionCall->function->argument);
            m_writer.Write(") + 0.5)");
            handled = true;
        }
        else if (HasOutputs(functionCall))
        {
            // The outputs are written, so they can't be converted. There are overloads for all combinations.
            OutputIdentifier(functionName);
            m_writer.Write("(");
            OutputExpression(functionCall->argument, &functionCall->function->argument->type);
            m_writer.Write(", ");
            OutputExpressionList(functionCall->argument->nextExpression);
            m_writer.Write(")");
            handled = true;
        }
        else if (String_Equal(functionName, "rsqrt"))
        {
            /* The documentation says that these functions return NaN for negative
             * arguments. However, testing with DX9 shader model 3 shows that they
             * most definitely do take the absolute value of the argument and do
             * NOT return NaN.
             * See https://github.com/projectM-visualizer/projectm/issues/724
             */
            m_writer.Write("inversesqrt(abs(");
            OutputExpressionList(functionCall->argument, functionCall->function->argument);
            m_writer.Write("))");
            handled = true;
        }
        else if (String_Equal(functionName, "sqrt") ||
            String_Equal(functionName, "log") ||
            String_Equal(functionName, "log2"))
        {
            /* See rsqrt above */
            m_writer.Write("%s(abs(", functionName);
            OutputExpressionList(functionCall->argument, functionCall->function->argument);
            m_writer.Write("))");
            handled = true;
        }
        else if (String_Equal(functionName, "log10"))
        {
            /* See rsqrt above regarding abs(). */
            m_writer.Write("(log(abs(");
            OutputExpressionList(functionCall->argument, functionCall->function->argument);
            m_writer.Write("))/log(10.0))");
            handled = true;
        }
        else if (String_Equal(functionName, "pow"))
        {
            HLSLExpression* argument[2];
            if (GetFunctionArguments(functionCall, argument, 2) != 2)
            {
                Error("%s expects 2 arguments", functionName);
                return;
            }

            /* See rsqrt above regarding abs(). Note that this behaves
             * as expected on some drivers but not others, so we add
             * the abs() call for compatibility across drivers.
             *
             * There's one special case though: if the exponent is a literal "1" (or "1.0"),
             * don't use pow() at all, just return the base (arg 1) unchanged, even if negative.
             * This is probably due to an HLSL compiler optimization which does the same thing.
             * When not optimized, pow(x, 1) with a negative value of x would return NaN instead.
             */
            if (argument[1]->nodeType == HLSLNodeType_LiteralExpression)
            {
                HLSLLiteralExpression* literalExpression = static_cast<HLSLLiteralExpression*>(argument[1]);
                float value = 0.0;
                bool found = false;
                switch (literalExpression->type)
                {
                    case HLSLBaseType_Float:
                        value = literalExpression->fValue;
                        found = true;
                        break;
                    case HLSLBaseType_Int:
                    case HLSLBaseType_Uint:
                        value = literalExpression->iValue;
                        found = true;
                        break;
                    case HLSLBaseType_Bool:
                        value = literalExpression->bValue;
                        found = true;
                        break;
                    default:
                        break;
                }

                // Replace the function call with just arg 1.
                if (found && value == 1.0)
                {
                    m_writer.Write("(");
                    OutputExpression(argument[0], &functionCall->function->returnType);
                    m_writer.Write(")");
                    handled = true;
                }
            }

            /* The Direct3D 9 compiler does the same with other constant exponents: it replaces whole numbers with
             * multiplications, so the result of an odd one keeps the sign of the base. In a constant vector, it
             * only does so for components which are exactly 1. */
            float exponent[4];
            if (!handled && (m_options.flags & Flag_AlternateNanPropagation))
            {
                int const components = m_tree->GetExpressionValue(argument[1], exponent);
                bool signedPower = components == 1 && std::fmod(std::fabs(exponent[0]), 2.0f) == 1.0f;
                for (int i = 0; components > 1 && i < components; i++)
                {
                    signedPower = signedPower || exponent[i] == 1.0f;
                }
                if (signedPower)
                {
                    m_writer.Write("%s(", components == 1 ? m_oddPowFunction : m_vectorPowFunction);
                    OutputExpression(argument[0], &functionCall->function->returnType);
                    m_writer.Write(",");
                    OutputExpression(argument[1], &functionCall->function->returnType);
                    m_writer.Write(")");
                    handled = true;
                }
            }

            // Other cases, including variable exponent arguments, will still call pow().
            if (!handled)
            {
                m_writer.Write("%s(abs(", (m_options.flags & Flag_AlternateNanPropagation) ? m_altPowFunction : "pow");
                OutputExpression(argument[0], &functionCall->function->returnType);
                m_writer.Write("),");
                OutputExpression(argument[1], &functionCall->function->returnType);
                m_writer.Write(")");
                handled = true;
            }
        }
        else if (String_Equal(functionName, "ldexp"))
        {
            /* HLSL has the second argument as float, while GLSL only supports ints, so we simulate the HLSL behaviour
             * by using the equivalent "x * exp2(exp)" expression. */
            HLSLExpression* argument[2];
            if (GetFunctionArguments(functionCall, argument, 2) != 2)
            {
                Error("%s expects 2 arguments", functionName);
                return;
            }
            m_writer.Write("(");
            OutputExpression(argument[0], &functionCall->function->returnType);
            m_writer.Write("*exp2(");
            OutputExpression(argument[1], &functionCall->function->returnType);
            m_writer.Write("))");
            handled = true;
        }

        else if (String_Equal(functionName, "normalize") && (m_options.flags & Flag_AlternateNanPropagation))
        {
            m_writer.Write("%s(", m_altNormalizeFunction);
            OutputExpressionList(functionCall->argument, functionCall->function->argument);
            m_writer.Write(")");
            handled = true;
        }
        else if (String_Equal(functionName, "all") || String_Equal(functionName, "any"))
        {
            /* GLSL only knows all() and any() for bool vectors, HLSL tests any type for "not zero". */
            HLSLExpression* argument[1];
            if (GetFunctionArguments(functionCall, argument, 1) != 1)
            {
                Error("%s expects 1 argument", functionName);
                return;
            }
            const HLSLType& type = functionCall->function->argument->type;
            if (IsScalarType(type))
            {
                m_writer.Write("bool(");
                OutputExpression(argument[0], &type);
                m_writer.Write(")");
            }
            else
            {
                m_writer.Write("%s(bvec%d(", functionName, baseTypeDescriptions[type.baseType].numComponents);
                OutputExpression(argument[0], &type);
                m_writer.Write("))");
            }
            handled = true;
        }

        if (!handled)
        {
            OutputIdentifier(functionName);
            m_writer.Write("(");
            OutputExpressionList(functionCall->argument, functionCall->function->argument);
            m_writer.Write(")");
        }
    }
    else
    {
        m_writer.Write("<unknown expression>");
    }

    if (fillsMatrix)
    {
        m_writer.Write("))");
    }
    else if (cast)
    {
        if (IsVectorType(dstType->baseType) || IsMatrixType(dstType->baseType))
        {
            CompleteConstructorArguments(expression, dstType->baseType);
        }

        m_writer.Write(")");
    }

}

void GLSLGenerator::OutputIdentifier(const char* name)
{

    // Remap intrinstic functions.
    if (String_Equal(name, "tex2D"))
    {
        name = m_versionLegacy ? "texture2D" : "texture";
    }
    else if (String_Equal(name, "tex2Dproj"))
    {
        name = m_versionLegacy ? "texture2DProj" : "textureProj";
    }
    else if (String_Equal(name, "texCUBE"))
    {
        name = m_versionLegacy ? "textureCube" : "texture";
    }
    else if (String_Equal(name, "tex3D"))
    {
        name = m_versionLegacy ? "texture3D" : "texture";
    }
    else if (String_Equal(name, "clip"))
    {
        name = m_clipFunction;
    }
    else if (String_Equal(name, "tex2Dlod"))
    {
        name = m_tex2DlodFunction;
    }
    else if (String_Equal(name, "tex2Dbias"))
    {
        name = m_tex2DbiasFunction;
    }
    else if (String_Equal(name, "tex2Dgrad"))
    {
        name = m_tex2DgradFunction;
    }
    else if (String_Equal(name, "tex2DArray"))
    {
        name = "texture";
    }
    else if (String_Equal(name, "texCUBEbias"))
    {
        name = m_texCUBEbiasFunction;
    }
	else if( String_Equal( name, "texCUBElod" ) )
	{
		name = m_texCUBElodFunction;
	}
    else if (String_Equal(name, "atan2"))
    {
        name = m_atan2Function;
    }
    else if (String_Equal(name, "sincos"))
    {
        name = m_sinCosFunction;
    }
    else if (String_Equal(name, "fmod"))
    {
        // GLSL's mod() returns a different result if one parameter is negative.
        name = m_fmodFunction;
    }
    else if (String_Equal(name, "lerp"))
    {
        name = "mix";
    }
    else if (String_Equal(name, "frac"))
    {
        name = "fract";
    }
    else if (String_Equal(name, "ddx"))
    {
        name = "dFdx";
    }
    else if (String_Equal(name, "ddy"))
    {
        name = "dFdy";
    }
    else if (String_Equal(name, "modf"))
    {
        name = m_modfFunction;
    }
    else if (String_Equal(name, "frexp"))
    {
        name = m_frexpFunction;
    }
    else if (String_Equal(name, "acos"))
    {
        name = m_acosFunction;
    }
    else if (String_Equal(name, "asin"))
    {
        name = m_asinFunction;
    }
    else
    {
        // The identifier could be a GLSL reserved word (if it's not also a HLSL reserved word).
        name = GetSafeIdentifierName(name);
    }
    m_writer.Write("%s", name);

}

void GLSLGenerator::OutputArguments(HLSLArgument* argument)
{
    int numArgs = 0;
    while (argument != NULL)
    {
        if (numArgs > 0)
        {
            m_writer.Write(", ");
        }

        switch (argument->modifier)
        {
        case HLSLArgumentModifier_In:
            m_writer.Write("in ");
            break;
        case HLSLArgumentModifier_Out:
            m_writer.Write("out ");
            break;
        case HLSLArgumentModifier_Inout:
            m_writer.Write("inout ");
            break;
        default:
            break;
        }

        OutputDeclaration(argument->type, argument->name);
        argument = argument->nextArgument;
        ++numArgs;
    }
}

void GLSLGenerator::OutputStatements(int indent, HLSLStatement* statement, const HLSLType* returnType)
{

    while (statement != NULL)
    {
        if (statement->hidden)
        {
            statement = statement->nextStatement;
            continue;
        }

        if (statement->nodeType == HLSLNodeType_Declaration)
        {
            HLSLDeclaration* declaration = static_cast<HLSLDeclaration*>(statement);

            // GLSL doesn't seem have texture uniforms, so just ignore them.
            if (declaration->type.baseType != HLSLBaseType_Texture)
            {
                bool skipAssignment = true;
                if (indent != 0)
                {
                    skipAssignment = false;
                }

                m_writer.BeginLine(indent, declaration->fileName, declaration->line);
                if (indent == 0 && (declaration->type.flags & HLSLTypeFlag_Uniform))
                {
                    // At the top level, we need the "uniform" keyword.
                    m_writer.Write("uniform ");
                    skipAssignment = false;
                }
                OutputDeclaration(declaration, skipAssignment);
                m_writer.EndLine(";");
            }
        }
        else if (statement->nodeType == HLSLNodeType_Struct)
        {
            HLSLStruct* structure = static_cast<HLSLStruct*>(statement);
            m_writer.WriteLine(indent, "struct %s {", structure->name);
            HLSLStructField* field = structure->field;
            while (field != NULL)
            {
                m_writer.BeginLine(indent + 1, field->fileName, field->line);
                OutputDeclaration(field->type, field->name);
                m_writer.Write(";");
                m_writer.EndLine();
                field = field->nextField;
            }
            m_writer.WriteLine(indent, "};");
        }
        else if (statement->nodeType == HLSLNodeType_Buffer)
        {
            HLSLBuffer* buffer = static_cast<HLSLBuffer*>(statement);
            OutputBuffer(indent, buffer);
        }
        else if (statement->nodeType == HLSLNodeType_Function)
        {
            HLSLFunction* function = static_cast<HLSLFunction*>(statement);

            // Use an alternate name for the function which is supposed to be entry point
            // so that we can supply our own function which will be the actual entry point.
            const char* functionName   = GetFunctionName(function);
            const char* returnTypeName = GetTypeName(function->returnType);

            m_writer.BeginLine(indent, function->fileName, function->line);
            m_writer.Write("%s %s(", returnTypeName, functionName);

            OutputArguments(function->argument);

            if (function->forward)
            {
                m_writer.WriteLine(indent, ");");
            }
            else
            {
                m_writer.Write(") {");
                m_writer.EndLine();

                OutputStatements(indent + 1, function->statement, &function->returnType);

                // HLSL accepts functions which don't return a value on every path, GLSL drivers may not.
                const HLSLStatement* lastStatement = function->statement;
                while (lastStatement != NULL && lastStatement->nextStatement != NULL)
                {
                    lastStatement = lastStatement->nextStatement;
                }
                if (function->returnType.baseType >= HLSLBaseType_FirstNumeric &&
                    function->returnType.baseType <= HLSLBaseType_LastNumeric &&
                    (lastStatement == NULL || lastStatement->nodeType != HLSLNodeType_ReturnStatement))
                {
                    m_writer.WriteLine(indent + 1, "return %s(0);", returnTypeName);
                }
                m_writer.WriteLine(indent, "}");
            }
        }
        else if (statement->nodeType == HLSLNodeType_ExpressionStatement)
        {
            HLSLExpressionStatement* expressionStatement = static_cast<HLSLExpressionStatement*>(statement);
            m_writer.BeginLine(indent, statement->fileName, statement->line);
            OutputExpression(expressionStatement->expression);
            m_writer.EndLine(";");
        }
        else if (statement->nodeType == HLSLNodeType_ReturnStatement)
        {
            HLSLReturnStatement* returnStatement = static_cast<HLSLReturnStatement*>(statement);
            if (returnStatement->expression != NULL)
            {
                m_writer.BeginLine(indent, returnStatement->fileName, returnStatement->line);
                m_writer.Write("return ");
                OutputExpression(returnStatement->expression, returnType);
                m_writer.EndLine(";");
            }
            else
            {
                m_writer.WriteLineTagged(indent, returnStatement->fileName, returnStatement->line, "return;");
            }
        }
        else if (statement->nodeType == HLSLNodeType_DiscardStatement)
        {
            HLSLDiscardStatement* discardStatement = static_cast<HLSLDiscardStatement*>(statement);
            if (m_target == Target_FragmentShader)
            {
                m_writer.WriteLineTagged(indent, discardStatement->fileName, discardStatement->line, "discard;");
            }
        }
        else if (statement->nodeType == HLSLNodeType_BreakStatement)
        {
            HLSLBreakStatement* breakStatement = static_cast<HLSLBreakStatement*>(statement);
            m_writer.WriteLineTagged(indent, breakStatement->fileName, breakStatement->line, "break;");
        }
        else if (statement->nodeType == HLSLNodeType_ContinueStatement)
        {
            HLSLContinueStatement* continueStatement = static_cast<HLSLContinueStatement*>(statement);
            m_writer.WriteLineTagged(indent, continueStatement->fileName, continueStatement->line, "continue;");
        }
        else if (statement->nodeType == HLSLNodeType_IfStatement)
        {
            HLSLIfStatement* ifStatement = static_cast<HLSLIfStatement*>(statement);
            m_writer.BeginLine(indent, ifStatement->fileName, ifStatement->line);
            m_writer.Write("if (");
            OutputExpression(ifStatement->condition, &kBoolType);
            m_writer.Write(") {");
            m_writer.EndLine();
            OutputStatements(indent + 1, ifStatement->statement, returnType);
            m_writer.WriteLine(indent, "}");
            if (ifStatement->elseStatement != NULL)
            {
                m_writer.WriteLine(indent, "else {");
                OutputStatements(indent + 1, ifStatement->elseStatement, returnType);
                m_writer.WriteLine(indent, "}");
            }
        }
        else if (statement->nodeType == HLSLNodeType_ForStatement)
        {
            HLSLForStatement* forStatement = static_cast<HLSLForStatement*>(statement);
            bool const declaresBefore = forStatement->initialization != NULL && forStatement->isVariableUsedLater;
            if (declaresBefore)
            {
                m_writer.BeginLine(indent, forStatement->fileName, forStatement->line);
                OutputDeclaration(forStatement->initialization, false);
                m_writer.EndLine(";");
            }
            m_writer.BeginLine(indent, forStatement->fileName, forStatement->line);
            m_writer.Write("for (");
            if (declaresBefore)
            {
                // Already written.
            }
            else if (forStatement->initialization != NULL)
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
            OutputExpressionList(forStatement->increment);
            m_writer.Write(") {");
            m_writer.EndLine();
            OutputStatements(indent + 1, forStatement->statement, returnType);
            m_writer.WriteLine(indent, "}");
        }
        else if (statement->nodeType == HLSLNodeType_WhileStatement)
        {
            HLSLWhileStatement* whileStatement = static_cast<HLSLWhileStatement*>(statement);
            m_writer.BeginLine(indent, whileStatement->fileName, whileStatement->line);
            m_writer.Write("while (");
            OutputExpression(whileStatement->condition, &kBoolType);
            m_writer.Write(") {");
            m_writer.EndLine();
            OutputStatements(indent + 1, whileStatement->statement, returnType);
            m_writer.WriteLine(indent, "}");
        }
        else if (statement->nodeType == HLSLNodeType_BlockStatement)
        {
            HLSLBlockStatement* blockStatement = static_cast<HLSLBlockStatement*>(statement);
            m_writer.WriteLine(indent, "{");
            OutputStatements(indent + 1, blockStatement->statement, returnType);
            m_writer.WriteLine(indent, "}");
        }
        else
        {
            // Unhanded statement type.
            ASSERT(0);
        }

        statement = statement->nextStatement;

    }

}

void GLSLGenerator::OutputBuffer(int indent, HLSLBuffer* buffer)
{
    // Empty uniform blocks cause compilation errors on NVIDIA, so don't emit them.
    if (buffer->field == NULL)
        return;

    if (m_options.flags & Flag_EmulateConstantBuffer)
    {
        unsigned int size = 0;
        LayoutBuffer(buffer, size);

        unsigned int uniformSize = (size + 3) / 4;

        m_writer.WriteLineTagged(indent, buffer->fileName, buffer->line, "uniform vec4 %s%s[%d];", m_options.constantBufferPrefix, buffer->name, uniformSize);
    }
    else
    {
        m_writer.WriteLineTagged(indent, buffer->fileName, buffer->line, "layout (std140) uniform %s%s {", m_options.constantBufferPrefix, buffer->name);
        HLSLDeclaration* field = buffer->field;
        while (field != NULL)
        {
            m_writer.BeginLine(indent + 1, field->fileName, field->line);
            OutputDeclaration(field->type, field->name);
            m_writer.Write(";");
            m_writer.EndLine();
            field = (HLSLDeclaration*)field->nextStatement;
        }
        m_writer.WriteLine(indent, "};");
    }
}

inline void alignForWrite(unsigned int& offset, unsigned int size)
{
    ASSERT(size <= 4);

    if (offset / 4 != (offset + size - 1) / 4)
        offset = (offset + 3) & ~3;
}

void GLSLGenerator::LayoutBuffer(HLSLBuffer* buffer, unsigned int& offset)
{
    for (HLSLDeclaration* field = buffer->field; field; field = (HLSLDeclaration*)field->nextStatement)
    {
        LayoutBuffer(field->type, offset);
    }
}

void GLSLGenerator::LayoutBuffer(const HLSLType& type, unsigned int& offset)
{
    LayoutBufferAlign(type, offset);

    if (type.array)
    {
        int arraySize = 0;
        m_tree->GetExpressionValue(type.arraySize, arraySize);

        unsigned int elementSize = 0;
        LayoutBufferElement(type, elementSize);

        unsigned int alignedElementSize = (elementSize + 3) & ~3;

        offset += alignedElementSize * arraySize;
    }
    else
    {
        LayoutBufferElement(type, offset);
    }
}

void GLSLGenerator::LayoutBufferElement(const HLSLType& type, unsigned int& offset)
{
    if (type.baseType == HLSLBaseType_Float)
    {
        offset += 1;
    }
    else if (type.baseType == HLSLBaseType_Float2)
    {
        offset += 2;
    }
    else if (type.baseType == HLSLBaseType_Float3)
    {
        offset += 3;
    }
    else if (type.baseType == HLSLBaseType_Float4)
    {
        offset += 4;
    }
    else if (type.baseType == HLSLBaseType_Float4x4)
    {
        offset += 16;
    }
    else if (type.baseType == HLSLBaseType_UserDefined)
    {
        HLSLStruct * st = m_tree->FindGlobalStruct(type.typeName);

        if (st)
        {
            for (HLSLStructField* field = st->field; field; field = field->nextField)
            {
                LayoutBuffer(field->type, offset);
            }
        }
        else
        {
            Error("Unknown type %s", type.typeName);
        }
    }
    else
    {
        Error("Constant buffer layout is not supported for %s", GetTypeName(type));
    }
}

void GLSLGenerator::LayoutBufferAlign(const HLSLType& type, unsigned int& offset)
{
    if (type.array)
    {
        alignForWrite(offset, 4);
    }
    else if (type.baseType == HLSLBaseType_Float)
    {
        alignForWrite(offset, 1);
    }
    else if (type.baseType == HLSLBaseType_Float2)
    {
        alignForWrite(offset, 2);
    }
    else if (type.baseType == HLSLBaseType_Float3)
    {
        alignForWrite(offset, 3);
    }
    else if (type.baseType == HLSLBaseType_Float4)
    {
        alignForWrite(offset, 4);
    }
    else if (type.baseType == HLSLBaseType_Float4x4)
    {
        alignForWrite(offset, 4);
    }
    else if (type.baseType == HLSLBaseType_UserDefined)
    {
        alignForWrite(offset, 4);
    }
    else
    {
        Error("Constant buffer layout is not supported for %s", GetTypeName(type));
    }
}

HLSLBuffer* GLSLGenerator::GetBufferAccessExpression(HLSLExpression* expression)
{
    if (expression->nodeType == HLSLNodeType_IdentifierExpression)
    {
        HLSLIdentifierExpression* identifierExpression = static_cast<HLSLIdentifierExpression*>(expression);

        if (identifierExpression->global)
        {
            HLSLDeclaration * declaration = m_tree->FindGlobalDeclaration(identifierExpression->name);

            if (declaration && declaration->buffer)
                return declaration->buffer;
        }
    }
    else if (expression->nodeType == HLSLNodeType_MemberAccess)
    {
        HLSLMemberAccess* memberAccess = static_cast<HLSLMemberAccess*>(expression);

        if (memberAccess->object->expressionType.baseType == HLSLBaseType_UserDefined)
            return GetBufferAccessExpression(memberAccess->object);
    }
    else if (expression->nodeType == HLSLNodeType_ArrayAccess)
    {
        HLSLArrayAccess* arrayAccess = static_cast<HLSLArrayAccess*>(expression);

        if (arrayAccess->array->expressionType.array)
            return GetBufferAccessExpression(arrayAccess->array);
    }

    return 0;
}

void GLSLGenerator::OutputBufferAccessExpression(HLSLBuffer* buffer, HLSLExpression* expression, const HLSLType& type, unsigned int postOffset)
{
    if (type.array)
    {
        Error("Constant buffer access is not supported for arrays (use indexing instead)");
    }
    else if (type.baseType == HLSLBaseType_Float)
    {
        m_writer.Write("%s%s[", m_options.constantBufferPrefix, buffer->name);
        unsigned int index = OutputBufferAccessIndex(expression, postOffset);
        m_writer.Write("%d].%c", index / 4, "xyzw"[index % 4]);
    }
    else if (type.baseType == HLSLBaseType_Float2)
    {
        m_writer.Write("%s%s[", m_options.constantBufferPrefix, buffer->name);
        unsigned int index = OutputBufferAccessIndex(expression, postOffset);
        m_writer.Write("%d].%s", index / 4, index % 4 == 0 ? "xy" : index % 4 == 1 ? "yz" : "zw");
    }
    else if (type.baseType == HLSLBaseType_Float3)
    {
        m_writer.Write("%s%s[", m_options.constantBufferPrefix, buffer->name);
        unsigned int index = OutputBufferAccessIndex(expression, postOffset);
        m_writer.Write("%d].%s", index / 4, index % 4 == 0 ? "xyz" : "yzw");
    }
    else if (type.baseType == HLSLBaseType_Float4)
    {
        m_writer.Write("%s%s[", m_options.constantBufferPrefix, buffer->name);
        unsigned int index = OutputBufferAccessIndex(expression, postOffset);
        ASSERT(index % 4 == 0);
        m_writer.Write("%d]", index / 4);
    }
    else if (type.baseType == HLSLBaseType_Float4x4)
    {
        m_writer.Write("mat4(");
        for (int i = 0; i < 4; ++i)
        {
            m_writer.Write("%s%s[", m_options.constantBufferPrefix, buffer->name);
            unsigned int index = OutputBufferAccessIndex(expression, postOffset + i * 4);
            ASSERT(index % 4 == 0);
            m_writer.Write("%d]%c", index / 4, i == 3 ? ')' : ',');
        }
    }
    else if (type.baseType == HLSLBaseType_UserDefined)
    {
        HLSLStruct * st = m_tree->FindGlobalStruct(type.typeName);

        if (st)
        {
            m_writer.Write("%s(", st->name);

            unsigned int offset = postOffset;

            for (HLSLStructField* field = st->field; field; field = field->nextField)
            {
                OutputBufferAccessExpression(buffer, expression, field->type, offset);

                if (field->nextField)
                    m_writer.Write(",");

                LayoutBuffer(field->type, offset);
            }

            m_writer.Write(")");
        }
        else
        {
            Error("Unknown type %s", type.typeName);
        }
    }
    else
    {
        Error("Constant buffer layout is not supported for %s", GetTypeName(type));
    }
}

unsigned int GLSLGenerator::OutputBufferAccessIndex(HLSLExpression* expression, unsigned int postOffset)
{
    if (expression->nodeType == HLSLNodeType_IdentifierExpression)
    {
        HLSLIdentifierExpression* identifierExpression = static_cast<HLSLIdentifierExpression*>(expression);
        ASSERT(identifierExpression->global);

        HLSLDeclaration * declaration = m_tree->FindGlobalDeclaration(identifierExpression->name);
        ASSERT(declaration);

        HLSLBuffer * buffer = declaration->buffer;
        ASSERT(buffer);

        unsigned int offset = 0;

        for (HLSLDeclaration* field = buffer->field; field; field = (HLSLDeclaration*)field->nextStatement)
        {
            if (field == declaration)
            {
                LayoutBufferAlign(field->type, offset);
                break;
            }

            LayoutBuffer(field->type, offset);
        }

        return offset + postOffset;
    }
    else if (expression->nodeType == HLSLNodeType_MemberAccess)
    {
        HLSLMemberAccess* memberAccess = static_cast<HLSLMemberAccess*>(expression);

        const HLSLType& type = memberAccess->object->expressionType;
        ASSERT(type.baseType == HLSLBaseType_UserDefined);

        HLSLStruct * st = m_tree->FindGlobalStruct(type.typeName);

        if (st)
        {
            unsigned int offset = 0;

            for (HLSLStructField* field = st->field; field; field = field->nextField)
            {
                if (field->name == memberAccess->field)
                {
                    LayoutBufferAlign(field->type, offset);
                    break;
                }

                LayoutBuffer(field->type, offset);
            }

            return offset + OutputBufferAccessIndex(memberAccess->object, postOffset);
        }
        else
        {
            Error("Unknown type %s", type.typeName);
        }
    }
    else if (expression->nodeType == HLSLNodeType_ArrayAccess)
    {
        HLSLArrayAccess* arrayAccess = static_cast<HLSLArrayAccess*>(expression);

        const HLSLType& type = arrayAccess->array->expressionType;
        ASSERT(type.array);

        unsigned int elementSize = 0;
        LayoutBufferElement(type, elementSize);

        unsigned int alignedElementSize = (elementSize + 3) & ~3;

        int arrayIndex = 0;
        if (m_tree->GetExpressionValue(arrayAccess->index, arrayIndex))
        {
            unsigned int offset = arrayIndex * alignedElementSize;

            return offset + OutputBufferAccessIndex(arrayAccess->array, postOffset);
        }
        else
        {
            m_writer.Write("%d*(", alignedElementSize / 4);
            OutputExpression(arrayAccess->index);
            m_writer.Write(")+");

            return OutputBufferAccessIndex(arrayAccess->array, postOffset);
        }
    }
    else
    {
        ASSERT(!"IsBufferAccessExpression should have returned false");
    }

    return 0;
}

HLSLFunction* GLSLGenerator::FindFunction(HLSLRoot* root, const char* name)
{
    HLSLStatement* statement = root->statement;
    while (statement != NULL)
    {
        if (statement->nodeType == HLSLNodeType_Function)
        {
            HLSLFunction* function = static_cast<HLSLFunction*>(statement);
            if (String_Equal(function->name, name))
            {
                return function;
            }
        }
        statement = statement->nextStatement;
    }
    return NULL;
}

HLSLStruct* GLSLGenerator::FindStruct(HLSLRoot* root, const char* name)
{
    HLSLStatement* statement = root->statement;
    while (statement != NULL)
    {
        if (statement->nodeType == HLSLNodeType_Struct)
        {
            HLSLStruct* structDeclaration = static_cast<HLSLStruct*>(statement);
            if (String_Equal(structDeclaration->name, name))
            {
                return structDeclaration;
            }
        }
        statement = statement->nextStatement;
    }
    return NULL;
}


const char* GLSLGenerator::GetAttribQualifier(AttributeModifier modifier)
{
    if (m_versionLegacy)
    {
        if (m_target == Target_VertexShader)
            return (modifier == AttributeModifier_In) ? "attribute" : "varying";
        else
            return (modifier == AttributeModifier_In) ? "varying" : "out";
    }
    else
    {
        return (modifier == AttributeModifier_In) ? "in" : "out";
    }
}

void GLSLGenerator::OutputAttribute(const HLSLType& type, const char* semantic, AttributeModifier modifier)
{
    const char* qualifier = GetAttribQualifier(modifier);
    const char* prefix = (modifier == AttributeModifier_In) ? m_inAttribPrefix : m_outAttribPrefix;

    HLSLRoot* root = m_tree->GetRoot();
    if (type.baseType == HLSLBaseType_UserDefined)
    {
        // If the argument is a struct with semantics specified, we need to
        // grab them.
        HLSLStruct* structDeclaration = FindStruct(root, type.typeName);
        ASSERT(structDeclaration != NULL);
        HLSLStructField* field = structDeclaration->field;
        while (field != NULL)
        {
            if (field->semantic != NULL && GetBuiltInSemantic(field->semantic, modifier) == NULL)
            {
                m_writer.Write( "%s ", qualifier );
				char attribName[ 64 ];
				String_Printf( attribName, 64, "%s%s", prefix, field->semantic );
				OutputDeclaration( field->type, attribName );
				m_writer.EndLine(";");
            }
            field = field->nextField;
        }
    }
    else if (semantic != NULL && GetBuiltInSemantic(semantic, modifier) == NULL)
    {
		m_writer.Write( "%s ", qualifier );
		char attribName[ 64 ];
		String_Printf( attribName, 64, "%s%s", prefix, semantic );
		OutputDeclaration( type, attribName );
		m_writer.EndLine(";");
    }
}

void GLSLGenerator::OutputAttributes(HLSLFunction* entryFunction)
{
    // Write out the input/output attributes to the shader.
    HLSLArgument* argument = entryFunction->argument;
    while (argument != NULL)
    {
        if (argument->modifier == HLSLArgumentModifier_None || argument->modifier == HLSLArgumentModifier_In)
            OutputAttribute(argument->type, argument->semantic, AttributeModifier_In);
        if (argument->modifier == HLSLArgumentModifier_Out)
            OutputAttribute(argument->type, argument->semantic, AttributeModifier_Out);

        argument = argument->nextArgument;
    }

    // Write out the output attributes from the shader.
    OutputAttribute(entryFunction->returnType, entryFunction->semantic, AttributeModifier_Out);
}

void GLSLGenerator::OutputSetOutAttribute(const char* semantic, const char* resultName)
{
    int outputIndex = -1;
    const char* builtInSemantic = GetBuiltInSemantic(semantic, AttributeModifier_Out, &outputIndex);
    if (builtInSemantic != NULL)
    {
        if (String_Equal(builtInSemantic, "gl_Position"))
        {
            if (m_options.flags & Flag_FlipPositionOutput)
            {
                // Mirror the y-coordinate when we're outputing from
                // the vertex shader so that we match the D3D texture
                // coordinate origin convention in render-to-texture
                // operations.
                // We also need to convert the normalized device
                // coordinates from the D3D convention of 0 to 1 to the
                // OpenGL convention of -1 to 1.
                m_writer.WriteLine(1, "vec4 temp = %s;", resultName);
                m_writer.WriteLine(1, "%s = temp * vec4(1,-1,2,1) - vec4(0,0,temp.w,0);", builtInSemantic);
            }
            else
            {
                m_writer.WriteLine(1, "%s = %s;", builtInSemantic, resultName);
            }

            m_outputPosition = true;
        }
        else if (String_Equal(builtInSemantic, "gl_FragDepth"))
        {
            // If the value goes outside of the 0 to 1 range, the
            // fragment will be rejected unlike in D3D, so clamp it.
            m_writer.WriteLine(1, "%s = clamp(float(%s), 0.0, 1.0);", builtInSemantic, resultName);
        }
        else if (outputIndex >= 0)
        {
            m_writer.WriteLine(1, "%s[%d] = %s;", builtInSemantic, outputIndex, resultName);
        }
        else
        {
            m_writer.WriteLine(1, "%s = %s;", builtInSemantic, resultName);
        }
    }
    else if (m_target == Target_FragmentShader)
    {
        Error("Output attribute %s does not map to any built-ins", semantic);
    }
    else
    {
        m_writer.WriteLine(1, "%s%s = %s;", m_outAttribPrefix, semantic, resultName);
    }
}

void GLSLGenerator::OutputEntryCaller(HLSLFunction* entryFunction)
{
    HLSLRoot* root = m_tree->GetRoot();

    m_writer.WriteLine(0, "void main() {");

    // Create local variables for each of the parameters we'll need to pass
    // into the entry point function.
    HLSLArgument* argument = entryFunction->argument;
    while (argument != NULL)
    {
        m_writer.BeginLine(1);
        OutputDeclaration(argument->type, argument->name);
        m_writer.EndLine(";");

        if (argument->modifier != HLSLArgumentModifier_Out)
        {
            // Set the value for the local variable.
            if (argument->type.baseType == HLSLBaseType_UserDefined)
            {
                HLSLStruct* structDeclaration = FindStruct(root, argument->type.typeName);
                ASSERT(structDeclaration != NULL);
                HLSLStructField* field = structDeclaration->field;
                while (field != NULL)
                {
                    if (field->semantic != NULL)
                    {
                        const char* builtInSemantic = GetBuiltInSemantic(field->semantic, AttributeModifier_In);
                        if (builtInSemantic)
                        {
                            m_writer.WriteLine(1, "%s.%s = %s;", GetSafeIdentifierName(argument->name), GetSafeIdentifierName(field->name), builtInSemantic);
                        }
                        else
                        {
                            m_writer.WriteLine(1, "%s.%s = %s%s;", GetSafeIdentifierName(argument->name), GetSafeIdentifierName(field->name), m_inAttribPrefix, field->semantic);
                        }
                    }
                    field = field->nextField;
                }
            }
            else if (argument->semantic != NULL)
            {
                const char* builtInSemantic = GetBuiltInSemantic(argument->semantic, AttributeModifier_In);
                if (builtInSemantic)
                {
                    m_writer.WriteLine(1, "%s = %s;", GetSafeIdentifierName(argument->name), builtInSemantic);
                }
                else
                {
                    m_writer.WriteLine(1, "%s = %s%s;", GetSafeIdentifierName(argument->name), m_inAttribPrefix, argument->semantic);
                }
            }
        }

        argument = argument->nextArgument;
    }


    // Initialize global variables
    for(HLSLDeclaration *declaration : globalVarsAssignments)
    {
        m_writer.BeginLine(1, declaration->fileName, declaration->line);
        // This is an assignment to the already declared global, so only write its name. For arrays,
        // OutputDeclarationBody() would add the size, e.g. "a[5] = ...", which assigns to an element out of bounds.
        m_writer.Write("%s", GetSafeIdentifierName(declaration->name));

        OutputDeclarationAssignment(declaration);
        m_writer.EndLine(";");
    }


    const char* resultName = "result";

    // Call the original entry function.
    m_writer.BeginLine(1);
    if (entryFunction->returnType.baseType != HLSLBaseType_Void)
        m_writer.Write("%s %s = ", GetTypeName(entryFunction->returnType), resultName);
    m_writer.Write("%s(", m_entryName);

    int numArgs = 0;
    argument = entryFunction->argument;
    while (argument != NULL)
    {
        if (numArgs > 0)
        {
            m_writer.Write(", ");
        }

        m_writer.Write("%s", GetSafeIdentifierName(argument->name));

        argument = argument->nextArgument;
        ++numArgs;
    }
    m_writer.EndLine(");");

    // Copy values from the result into the out attributes as necessary.
    argument = entryFunction->argument;
    while (argument != NULL)
    {
        if (argument->modifier == HLSLArgumentModifier_Out && argument->semantic)
            OutputSetOutAttribute(argument->semantic, GetSafeIdentifierName(argument->name));

        argument = argument->nextArgument;
    }

    if (entryFunction->returnType.baseType == HLSLBaseType_UserDefined)
    {
        HLSLStruct* structDeclaration = FindStruct(root, entryFunction->returnType.typeName);
        ASSERT(structDeclaration != NULL);
        HLSLStructField* field = structDeclaration->field;
        while (field != NULL)
        {
            char fieldResultName[1024];
            String_Printf( fieldResultName, sizeof(fieldResultName), "%s.%s", resultName, field->name );
            OutputSetOutAttribute( field->semantic, fieldResultName );
            field = field->nextField;
        }
    }
    else if (entryFunction->semantic != NULL)
    {
        OutputSetOutAttribute(entryFunction->semantic, resultName);
    }

    m_writer.WriteLine(0, "}");
}

void GLSLGenerator::OutputDeclaration(HLSLDeclaration* declaration, const bool skipAssignment)
{
	OutputDeclarationType( declaration->type );

	HLSLDeclaration* lastDecl = nullptr;
	while( declaration )
	{
		if( lastDecl )
			m_writer.Write( ", " );

		if( skipAssignment && declaration->type.array && declaration->type.arraySize == NULL && declaration->assignment != NULL )
		{
			// The values are assigned later, and an array without a size can't be assigned as a whole.
			int components = 0;
			for( HLSLExpression* value = declaration->assignment; value != NULL; value = value->nextExpression )
			{
				components += baseTypeDescriptions[value->expressionType.baseType].numComponents * baseTypeDescriptions[value->expressionType.baseType].height;
			}
			int const elementComponents = baseTypeDescriptions[declaration->type.baseType].numComponents * baseTypeDescriptions[declaration->type.baseType].height;
			int const elements = declaration->type.baseType == HLSLBaseType_UserDefined ? GetStructArraySize( declaration )
			                     : elementComponents > 0 ? components / elementComponents : components;
			m_writer.Write( "%s[%d]", GetSafeIdentifierName( declaration->name ), elements );
		}
		else
		{
			OutputDeclarationBody( declaration->type, GetSafeIdentifierName( declaration->name ) );
		}

		if( declaration->assignment != NULL )
		{
            if (!skipAssignment)
            {
                OutputDeclarationAssignment(declaration);
            }
            else
            {
                globalVarsAssignments.push_back(declaration);
            }
        }

		lastDecl = declaration;
		declaration = declaration->nextDeclaration;
	}
}

void GLSLGenerator::OutputDeclarationAssignment(HLSLDeclaration* declaration)
{
   m_writer.Write( " = " );
   if( declaration->type.array )
   {
       OutputArrayInitializer( declaration );
   }
   else
   {
       bool matrixCtorNeeded = false;
       if (IsMatrixType(declaration->type.baseType))
       {
           matrixCtor ctor = matrixCtorBuilder(declaration->type, declaration->assignment);
           if (std::find(matrixCtors.cbegin(), matrixCtors.cend(), ctor) != matrixCtors.cend())
           {
               matrixCtorNeeded = true;
           }
       }

       if (matrixCtorNeeded)
       {
           // Matrix contructors needs to be adapted since GLSL access a matrix as m[c][r] while HLSL is m[r][c]
           matrixCtor ctor = matrixCtorBuilder(declaration->type, declaration->assignment);
           m_writer.Write("%s(", matrixCtorsId[ctor].c_str());
           OutputExpressionList(declaration->assignment);
           m_writer.Write(")");
       }
       else if (declaration->type.baseType == HLSLBaseType_UserDefined)
       {
           // The constructor of a structure needs the value of each field.
           OutputExpressionList( declaration->assignment );
       }
       else
       {
           m_writer.Write( "%s( ", GetTypeName( declaration->type ) );
           OutputExpressionList( declaration->assignment );
           m_writer.Write( " )" );
       }
   }
}

int GLSLGenerator::GetStructValueCount(HLSLDeclaration* declaration) const
{
    HLSLStruct* const structure = m_tree->FindGlobalStruct(declaration->type.typeName);
    if (structure == NULL || declaration->assignment == NULL || declaration->assignment->expressionType.baseType == HLSLBaseType_UserDefined)
    {
        return 1;
    }
    int fields = 0;
    for (HLSLStructField* field = structure->field; field != NULL; field = field->nextField)
    {
        ++fields;
    }
    return fields > 0 ? fields : 1;
}

int GLSLGenerator::GetStructArraySize(HLSLDeclaration* declaration) const
{
    int values = 0;
    for (HLSLExpression* value = declaration->assignment; value != NULL; value = value->nextExpression)
    {
        ++values;
    }
    int const valuesPerElement = GetStructValueCount(declaration);
    return (values + valuesPerElement - 1) / valuesPerElement;
}

void GLSLGenerator::OutputStructArrayInitializer(HLSLDeclaration* declaration)
{
    const char* typeName = GetTypeName(declaration->type);
    int const valuesPerElement = GetStructValueCount(declaration);
    m_writer.Write("%s[]( ", typeName);
    if (valuesPerElement == 1)
    {
        OutputExpressionList(declaration->assignment);
    }
    else
    {
        // The list has the values of all fields, but GLSL needs one constructor per structure.
        HLSLStruct* const structure = m_tree->FindGlobalStruct(declaration->type.typeName);
        HLSLStructField* field = NULL;
        for (HLSLExpression* value = declaration->assignment; value != NULL; value = value->nextExpression)
        {
            if (field == NULL)
            {
                field = structure->field;
                m_writer.Write("%s(", typeName);
            }
            OutputExpression(value, &field->type);
            field = field->nextField;
            if (field == NULL || value->nextExpression == NULL)
            {
                m_writer.Write(")");
            }
            if (value->nextExpression != NULL)
            {
                m_writer.Write(", ");
            }
        }
    }
    m_writer.Write(" )");
}

void GLSLGenerator::OutputArrayInitializer(HLSLDeclaration* declaration)
{
    if (declaration->type.baseType == HLSLBaseType_UserDefined)
    {
        OutputStructArrayInitializer(declaration);
        return;
    }

    const char* typeName = GetTypeName(declaration->type);
    int const elementComponents = baseTypeDescriptions[declaration->type.baseType].numComponents *
                                  baseTypeDescriptions[declaration->type.baseType].height;

    // HLSL allows a flat list of values for an array of vectors, e.g. "float2 a[2] = {1, 2, 3, 4}".
    // GLSL needs one constructor per element.
    bool isFlatList = false;
    int components = 0;
    for (HLSLExpression* value = declaration->assignment; value != NULL; value = value->nextExpression)
    {
        int const valueComponents = baseTypeDescriptions[value->expressionType.baseType].numComponents *
                                    baseTypeDescriptions[value->expressionType.baseType].height;
        isFlatList = isFlatList || (elementComponents > 1 && valueComponents < elementComponents);
        components += valueComponents;
    }

    m_writer.Write("%s[]( ", typeName);

    // A vector in the list can also fill several elements, e.g. "float a[8] = {q, r}" with two vectors of four values.
    std::vector<std::pair<HLSLExpression*, int>> allComponents;
    bool isVectorSplit = false;
    for (HLSLExpression* value = declaration->assignment; value != NULL; value = value->nextExpression)
    {
        auto const& description = baseTypeDescriptions[value->expressionType.baseType];
        if (description.numDimensions > 1 || value->expressionType.array || elementComponents > 4)
        {
            isVectorSplit = false;
            break;
        }
        isVectorSplit = isVectorSplit || description.numComponents > elementComponents;
        for (int component = 0; component < description.numComponents; ++component)
        {
            allComponents.emplace_back(value, description.numComponents > 1 ? component : -1);
        }
    }
    if (isVectorSplit && elementComponents > 0 && allComponents.size() == static_cast<size_t>(components) && components % elementComponents == 0)
    {
        for (int i = 0; i < components; ++i)
        {
            if (i % elementComponents == 0)
            {
                m_writer.Write("%s%s(", i > 0 ? ", " : "", typeName);
            }
            else
            {
                m_writer.Write(", ");
            }
            OutputExpression(allComponents[i].first);
            if (allComponents[i].second >= 0)
            {
                m_writer.Write(".%c", "xyzw"[allComponents[i].second]);
            }
            if (i % elementComponents == elementComponents - 1)
            {
                m_writer.Write(")");
            }
        }
    }
    else if (!isFlatList || elementComponents == 0 || components % elementComponents != 0)
    {
        OutputExpressionList(declaration->assignment);
    }
    else
    {
        components = 0;
        for (HLSLExpression* value = declaration->assignment; value != NULL; value = value->nextExpression)
        {
            if (components == 0)
            {
                m_writer.Write("%s(", typeName);
            }
            OutputExpression(value);
            components += baseTypeDescriptions[value->expressionType.baseType].numComponents *
                          baseTypeDescriptions[value->expressionType.baseType].height;
            if (components >= elementComponents)
            {
                m_writer.Write(")");
                components = 0;
            }
            if (value->nextExpression != NULL)
            {
                m_writer.Write(", ");
            }
        }
        if (components != 0)
        {
            m_writer.Write(")");
        }
    }
    m_writer.Write(" )");
}

void GLSLGenerator::OutputDeclaration(const HLSLType& type, const char* name)
{
	OutputDeclarationType( type );
	OutputDeclarationBody( type, name );
}

void GLSLGenerator::OutputDeclarationType( const HLSLType& type )
{
	m_writer.Write( "%s ", GetTypeName( type ) );
}

void GLSLGenerator::OutputDeclarationBody( const HLSLType& type, const char* name )
{
	if( !type.array )
	{
		m_writer.Write( "%s", GetSafeIdentifierName( name ) );
	}
	else
	{
		m_writer.Write( "%s[", GetSafeIdentifierName( name ) );
		int arraySize = 0;
		if( type.arraySize != NULL && m_tree->GetExpressionValue( type.arraySize, arraySize ) )
		{
			// Global constants lose their "const" in GLSL, and could not be used here.
			m_writer.Write( "%d", arraySize );
		}
		else if( type.arraySize != NULL )
		{
			OutputExpression( type.arraySize );
		}
		m_writer.Write( "]" );
	}
}

void GLSLGenerator::OutputCast(const HLSLType& type)
{
    if ((m_version == Version_110 || m_version == Version_120) && type.baseType == HLSLBaseType_Float3x3)
        m_writer.Write("%s", m_matrixCtorFunction);
    else
        OutputDeclaration(type, "");
}

void GLSLGenerator::Error(const char* format, ...)
{
    // It's not always convenient to stop executing when an error occurs,
    // so just track once we've hit an error and stop reporting them until
    // we successfully bail out of execution.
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

const char* GLSLGenerator::GetSafeIdentifierName(const char* name) const
{
    for (int i = 0; i < s_numReservedWords; ++i)
    {
        if (String_Equal(s_reservedWord[i], name))
        {
            return m_reservedWord[i];
        }
    }

    // Two underscores are reserved in GLSL. The names of textures have to stay the same.
    if (strstr(name, "__") != NULL && strncmp(name, "sampler_", 8) != 0 && strncmp(name, "texsize_", 8) != 0)
    {
        std::string safeName(name);
        for (size_t found = safeName.find("__"); found != std::string::npos; found = safeName.find("__", found))
        {
            safeName.replace(found, 2, "_u_");
        }
        while (m_tree->GetContainsString(safeName.c_str()) && m_changedNames.count(safeName) == 0)
        {
            safeName += "u";
        }
        m_changedNames.insert(safeName);
        return m_tree->AddString(safeName.c_str());
    }
    return name;
}

const char* GLSLGenerator::GetFunctionName(const HLSLFunction* function) const
{
    if (function->hidesIntrinsic)
    {
        return m_tree->AddString((std::string(function->name) + "_user").c_str());
    }
    return GetSafeIdentifierName(function->name);
}

bool GLSLGenerator::ChooseUniqueName(const char* base, char* dst, int dstLength) const
{
    for (int i = 0; i < 1024; ++i)
    {
        String_Printf(dst, dstLength, "%s%d", base, i);
        if (!m_tree->GetContainsString(dst))
        {
            return true;
        }
    }
    return false;
}

const char* GLSLGenerator::GetBuiltInSemantic(const char* semantic, AttributeModifier modifier, int* outputIndex)
{
    if (outputIndex)
        *outputIndex = -1;

    if (m_target == Target_VertexShader && modifier == AttributeModifier_Out && String_Equal(semantic, "POSITION"))
        return "gl_Position";

    if (m_target == Target_VertexShader && modifier == AttributeModifier_Out && String_Equal(semantic, "SV_Position"))
        return "gl_Position";

    if (m_target == Target_VertexShader && modifier == AttributeModifier_Out && String_Equal(semantic, "PSIZE"))
        return "gl_PointSize";

    if (m_target == Target_VertexShader && modifier == AttributeModifier_In && String_Equal(semantic, "SV_InstanceID"))
        return "gl_InstanceID";

    if (m_target == Target_FragmentShader && modifier == AttributeModifier_Out && String_Equal(semantic, "SV_Depth"))
        return "gl_FragDepth";

    if (m_target == Target_FragmentShader && modifier == AttributeModifier_In && String_Equal(semantic, "SV_Position"))
        return "gl_FragCoord";

    if (m_target == Target_FragmentShader && modifier == AttributeModifier_Out)
    {
        int index = -1;

        if (strncmp(semantic, "COLOR", 5) == 0)
            index = atoi(semantic + 5);
        else if (strncmp(semantic, "SV_Target", 9) == 0)
            index = atoi(semantic + 9);

        if (index >= 0)
        {
            if (m_outputTargets <= index)
                m_outputTargets = index + 1;

            if (outputIndex)
                *outputIndex = index;

            return m_versionLegacy ? "gl_FragData" : "rast_FragData";
        }
    }

    return NULL;
}

void GLSLGenerator::CompleteConstructorArguments(HLSLExpression* expression, HLSLBaseType dstType)
{
    int nbComponentsProvided = 0;
    int nbComponentsNeeded = 0;

    const BaseTypeDescription& dstTypeDesc = baseTypeDescriptions[dstType];
    nbComponentsNeeded = dstTypeDesc.numComponents * dstTypeDesc.height;

    const BaseTypeDescription& srcTypeDesc = baseTypeDescriptions[expression->expressionType.baseType];
    nbComponentsProvided = srcTypeDesc.numComponents * srcTypeDesc.height;
    if (IsMatrixType(expression->expressionType.baseType) ||
        IsVectorType(expression->expressionType.baseType) )
    {
        for(int i = nbComponentsProvided; i < nbComponentsNeeded; i++)
        {
            m_writer.Write(", 0");
        }
    }
}


void GLSLGenerator::OutputMatrixCtors() {
    for(matrixCtor & ctor : matrixCtors)
    {
        m_writer.Write("%s %s(",
                            GetTypeName(HLSLType(ctor.matrixType)),
                            matrixCtorsId[ctor].c_str());
        int argNum = 0;
        for(HLSLBaseType argType : ctor.argumentTypes)
        {
            if (argNum == 0)
            {
                m_writer.Write("%s %c", GetTypeName(HLSLType(argType)), 'a' + argNum);
            }
            else
            {
                m_writer.Write(", %s %c", GetTypeName(HLSLType(argType)), 'a' + argNum);
            }
            argNum++;
        }
        m_writer.Write( ") { return %s(", GetTypeName(HLSLType(ctor.matrixType)));

        const BaseTypeDescription& ctorTypeDesc = baseTypeDescriptions[ctor.matrixType];
        std::vector<std::string> args(ctorTypeDesc.numComponents * ctorTypeDesc.height, "0");
        int argNumIn = 0;
        int argNumOut = 0;
        for(HLSLBaseType argType : ctor.argumentTypes)
        {
            std::string arg;
            arg += 'a' + argNumIn;

            if (IsScalarType(argType))
            {
                int index = (argNumOut % ctorTypeDesc.height) * (ctorTypeDesc.numComponents) +
                            (argNumOut / ctorTypeDesc.height);
                args[index] = arg;
                argNumOut++;
            }
            else if (IsVectorType(argType))
            {
                const BaseTypeDescription& argTypeDesc = baseTypeDescriptions[argType];
                for(int dim = 0; dim < argTypeDesc.numComponents; dim++)
                {
                    std::string argVect = arg + ".";
                    argVect += "xyzw"[dim];
                    int index = (argNumOut % ctorTypeDesc.height) * (ctorTypeDesc.numComponents) +
                                (argNumOut / ctorTypeDesc.height);
                    args[index] = argVect;
                    argNumOut++;
                }
            }

            argNumIn++;
        }

        bool first = true;
        for(std::string & arg : args)
        {
            if (!first)
            {
                m_writer.Write(",%s", arg.c_str());
            }
            else
            {
                m_writer.Write("%s", arg.c_str());
            }
            first = false;
        }

        m_writer.Write("); }");
        m_writer.EndLine();
    }
}


}
