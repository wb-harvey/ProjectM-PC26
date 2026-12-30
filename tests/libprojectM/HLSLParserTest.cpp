#include <gtest/gtest.h>

#include <Engine.h>
#include <GLSLGenerator.h>
#include <HLSLParser.h>
#include <HLSLTree.h>

#include <cstring>
#include <locale>
#include <string>

namespace {

bool ParseHLSL(const char* code)
{
    M4::Allocator allocator;
    M4::HLSLTree tree(&allocator);
    M4::HLSLParser parser(&allocator, &tree);
    return parser.Parse("test.hlsl", code, strlen(code));
}

std::string Translate(const std::string& globals, const std::string& body)
{
    std::string const code = globals + "void PS(float2 uv : TEXCOORD0, out float4 c : COLOR0) {\n" + body + "\n}\n";
    M4::Allocator allocator;
    M4::HLSLTree tree(&allocator);
    M4::HLSLParser parser(&allocator, &tree);
    std::string preprocessed;
    if (!parser.ApplyPreprocessor("", code.c_str(), code.size(), preprocessed) ||
        !parser.Parse("", preprocessed.c_str(), preprocessed.size()))
    {
        return "parse error";
    }

    M4::GLSLGenerator generator;
    if (!generator.Generate(&tree, M4::GLSLGenerator::Target_FragmentShader, M4::GLSLGenerator::Version_330, "PS"))
    {
        return "generator error";
    }
    return generator.GetResult();
}

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

} // namespace

// Regression test for issue #940: parenthesized constructor with binary operator
// was rejected with "expected ';'" error.
TEST(HLSLParser, ParenthesizedConstructorWithMultiply)
{
    EXPECT_TRUE(ParseHLSL(
        "float scalar = 2.0;\n"
        "float2 var = (float2(1.0, 2.0)) * scalar;\n"
    ));
}

TEST(HLSLParser, ParenthesizedConstructorWithAdd)
{
    EXPECT_TRUE(ParseHLSL(
        "float2 var = (float2(1.0, 2.0)) + float2(3.0, 4.0);\n"
    ));
}

TEST(HLSLParser, DoubleNestedParensWithOperator)
{
    EXPECT_TRUE(ParseHLSL(
        "float2 var = ((float2(1.0, 2.0))) * 2.0;\n"
    ));
}

TEST(HLSLParser, BothOperandsParenthesized)
{
    EXPECT_TRUE(ParseHLSL(
        "float2 var = (float2(1.0, 2.0)) * (float2(3.0, 4.0));\n"
    ));
}

TEST(HLSLParser, ChainedOperatorsAfterParens)
{
    EXPECT_TRUE(ParseHLSL(
        "float a = 1.0; float b = 2.0; float c = 3.0;\n"
        "float x = (a) * b + c;\n"
    ));
}

TEST(HLSLParser, ConstructorWithoutParensStillWorks)
{
    EXPECT_TRUE(ParseHLSL(
        "float2 var = float2(1.0, 2.0) * 2.0;\n"
    ));
}

TEST(HLSLParser, StringToDoubleStopsAfterNumber)
{
    const char* str = "1.5) * x;";
    char* end = nullptr;
    EXPECT_DOUBLE_EQ(M4::String_ToDouble(str, &end), 1.5);
    EXPECT_EQ(end, str + 3);
}

TEST(HLSLParser, StringToDoubleWithExponent)
{
    const char* str = "1e-3;";
    char* end = nullptr;
    EXPECT_DOUBLE_EQ(M4::String_ToDouble(str, &end), 0.001);
    EXPECT_EQ(end, str + 4);
}

TEST(HLSLParser, StringToDoubleAtEndOfInput)
{
    const char* str = ".25";
    char* end = nullptr;
    EXPECT_DOUBLE_EQ(M4::String_ToDouble(str, &end), 0.25);
    EXPECT_EQ(end, str + 3);
}

TEST(HLSLParser, StringToDoubleRejectsIdentifier)
{
    const char* str = "e1 = 2.0;";
    char* end = nullptr;
    M4::String_ToDouble(str, &end);
    EXPECT_EQ(end, str);
}

// Operators behind a parenthesized constructor belong to the outer expression.
TEST(HLSLParser, ParenthesizedConstructorKeepsOperatorPrecedence)
{
    std::string const globals = "uniform float3 y; uniform float3 z;\n";
    EXPECT_TRUE(Contains(Translate(globals, "float3 r = z - (float3(1,2,3) + y) - y;"), "((z - (vec3(1, 2, 3) + y)) - y)"));
    EXPECT_TRUE(Contains(Translate(globals, "float3 r = y * (float3(1,2,3) + y) + z;"), "((y * (vec3(1, 2, 3) + y)) + z)"));
    EXPECT_TRUE(Contains(Translate(globals, "float3 r = ((float3(1,2,3).xyy * y) * z).xyz;"), "(((vec3(1, 2, 3)).xyy * y) * z)).xyz"));
}

TEST(HLSLParser, CastAppliesToNextOperandOnly)
{
    EXPECT_TRUE(Contains(Translate("uniform float x; uniform float b;\n", "float r = (int)x + b;"), "int (x)) + b)"));
}

TEST(HLSLParser, NestedConditionalOperators)
{
    std::string const globals = "uniform float x; uniform float b; uniform float d;\n";
    EXPECT_TRUE(Contains(Translate(globals, "float r = x > b ? b : x > d ? d : x;"), "?(b):((((x > d))?(d):(x)))"));
    EXPECT_TRUE(Contains(Translate(globals, "float r = x > b ? x > d ? d : x : b;"), "?((((x > d))?(d):(x))):(b)"));
}

TEST(HLSLParser, MacroWithDeclaration)
{
    EXPECT_TRUE(Contains(Translate("#define decl uniform float value;\ndecl\n", "c = value;"), "uniform float value"));
}

TEST(HLSLParser, FlatArrayInitializer)
{
    std::string const result = Translate("static const float2 samples[2] = {1,2,3,4};\n", "c = samples[1].xyxy;");
    EXPECT_TRUE(Contains(result, "samples = vec2[]( vec2(1, 2), vec2(3, 4) )"));
}

TEST(HLSLParser, NamesReservedInGLSL)
{
    std::string const result = Translate("float noise2(float2 u) { return u.x; }\n", "float3 sample = 1; sample = sample * noise2(uv);");
    EXPECT_FALSE(Contains(result, " noise2("));
    EXPECT_FALSE(Contains(result, "sample "));
    EXPECT_FALSE(Contains(result, "error"));
}

TEST(HLSLParser, FunctionWithoutReturnValue)
{
    EXPECT_TRUE(Contains(Translate("float2 nothing(float2 u) { }\n", "c = nothing(uv).xyxy;"), "return vec2(0);"));
}

TEST(HLSLParser, SaturateBool)
{
    EXPECT_TRUE(Contains(Translate("uniform float x;\n", "float r = saturate(!x);"), "clamp(float ("));
}

TEST(HLSLParser, NegatedComparison)
{
    // The Direct3D 9 compiler ignores the sign.
    EXPECT_FALSE(Contains(Translate("uniform float x; uniform float b;\n", "float r = -(x < 0.5) * b;"), "(-"));
}

TEST(HLSLParser, CommaExpressionUsesLastValue)
{
    std::string const globals = "uniform float x; uniform float b;\n";
    EXPECT_TRUE(Contains(Translate(globals, "float r = (x, b, 0.25);"), "float r = float( float(0.25) )"));
    EXPECT_TRUE(Contains(Translate(globals, "float r = (float2(1,2), b);"), "float r = float( b )"));
}

TEST(HLSLParser, AssignedUniformKeepsOtherComponents)
{
    std::string const result = Translate("uniform float4 q; float other() { return q.y; }\n", "q.x = 1; c = q.y + other();");
    EXPECT_TRUE(Contains(result, "(newq = q);"));
    EXPECT_TRUE(Contains(result, "return (newq).y;"));
    EXPECT_FALSE(Contains(result, "(q).y"));
}

TEST(HLSLParser, LocalVariableUsesTheOneItReplaces)
{
    // MilkDrop defines "aspect" as a macro. In the initial value, the name still means the outer variable.
    auto const result = Translate("float4 _c0;\n#define aspect _c0\n",
                                  "float aspect = aspect.x / aspect.y;\nc = float4(aspect, 0, 0, 1);");
    EXPECT_FALSE(Contains(result, "error"));
}

TEST(HLSLParser, ForLoopParts)
{
    EXPECT_FALSE(Contains(Translate("", "float s;\nfor (s = 0.1; s < 1.0; ) s += s;\nc = s;"), "error"));
    EXPECT_FALSE(Contains(Translate("", "for (;;) break;\nc = 1;"), "error"));

    auto const result = Translate("", "int i; float a, b = 0;\nfor (i = 0, a = 1; i < 4; i++, a += b = 2.0) c = a;\nc = a;");
    EXPECT_FALSE(Contains(result, "error"));
    EXPECT_TRUE(Contains(result, "(i++)"));
    EXPECT_TRUE(Contains(result, "b = "));
}

TEST(HLSLParser, VectorSincos)
{
    EXPECT_TRUE(Contains(Translate("", "float3 s, k;\nsincos(uv.xyx, s, k);\nc = float4(s, k.x);"), ", s, k)"));
}

TEST(HLSLParser, PreprocessorConditions)
{
    std::string const body = "\nc = VALUE;";
    EXPECT_FALSE(Contains(Translate("# define VALUE 1.0 // comment\n", body), "error"));
    EXPECT_TRUE(Contains(Translate("#define A 2\n#if A > 1 && defined(A)\n#define VALUE 7.0\n#else\n#define VALUE 8.0\n#endif\n", body), "7"));
    EXPECT_TRUE(Contains(Translate("#ifdef A\n#define VALUE 7.0\n#else\n#define VALUE 8.0\n#endif\n", body), "8"));
    EXPECT_TRUE(Contains(Translate("#define A 2\n#if A == 1\n#define VALUE 6.0\n#elif A == 2\n#define VALUE 7.0\n#else\n#define VALUE 8.0\n#endif\n", body), "7"));
    EXPECT_TRUE(Contains(Translate("#ifndef A\n#define VALUE 7.0\n#endif\n", body), "7"));

    // Not closed.
    EXPECT_TRUE(Contains(Translate("#if 1\n#define VALUE 7.0\n", body), "error"));
}

TEST(HLSLParser, ReturnWithoutValue)
{
    auto const result = Translate("void f(float x, inout float r) { if (x > 0.5) return; r = 2.0; }\n", "float a = 1.0; f(uv.x, a); c = float4(a, a, a, a);");
    EXPECT_TRUE(Contains(result, "return;"));
}

TEST(HLSLParser, ArraySizeFromExpression)
{
    M4::GLSLGenerator::Options const options(M4::GLSLGenerator::Flag_AlternateNanPropagation);
    std::string const code = "const int R = 3;\nvoid PS(float2 uv : TEXCOORD0, out float4 c : COLOR0) { float x[(4 + 2 * R) / 2]; x[0] = uv.x; c = float4(x[0], 0.0, 0.0, 1.0); }\n";
    M4::Allocator allocator;
    M4::HLSLTree tree(&allocator);
    M4::HLSLParser parser(&allocator, &tree);
    ASSERT_TRUE(parser.Parse("", code.c_str(), code.size()));
    M4::GLSLGenerator generator;
    ASSERT_TRUE(generator.Generate(&tree, M4::GLSLGenerator::Target_FragmentShader, M4::GLSLGenerator::Version_330, "PS", options));
    EXPECT_TRUE(Contains(generator.GetResult(), "x[5]"));
}

TEST(HLSLParser, ReservedWordsOfGLSL)
{
    EXPECT_FALSE(Contains(Translate("float f(float flat) { return flat; }\n", "c = float4(f(uv.x), 0.0, 0.0, 1.0);"), "float flat)"));
}

TEST(HLSLParser, AnyAndAllOfBooleans)
{
    auto const result = Translate("", "bool2 b = bool2(uv.x > 0.0, uv.y > 0.0); c = any(b) && all(b) ? 1.0 : 0.0;");
    EXPECT_FALSE(Contains(result, "error"));
}

TEST(HLSLParser, LongNames)
{
    EXPECT_FALSE(Contains(Translate("", "float " + std::string(255, 'a') + " = 1.0; c = 1.0;"), "error"));
    EXPECT_TRUE(Contains(Translate("", "float " + std::string(256, 'a') + " = 1.0; c = 1.0;"), "error"));
    EXPECT_TRUE(Contains(Translate("", "float " + std::string(100000, 'a') + " = 1.0; c = 1.0;"), "error"));
}

TEST(HLSLParser, DamagedMacros)
{
    for (auto const* macro : {"#define A(1) 1\n", "#define A(x\n", "#define A(x, 1\n", "#define A 1 /* not closed\n"})
    {
        EXPECT_TRUE(Contains(Translate(macro, "c = 1.0;"), "error")) << macro;
    }
    // A # which doesn't belong to an argument.
    EXPECT_TRUE(Contains(Translate("#define A(x) x#y#x\n", "c = A(1.0);"), "error"));
}

TEST(HLSLParser, MacrosUsingThemselves)
{
    // The inner name is not replaced again.
    EXPECT_FALSE(Contains(Translate("#define sin(x) (sin(x) + 1.0)\n", "c = sin(1.0);"), "error"));
    EXPECT_TRUE(Contains(Translate("#define A(x) A(x) + 1\n", "c = A(1.0);"), "error"));
    EXPECT_TRUE(Contains(Translate("#define A B\n#define B A\n", "c = A;"), "error"));
    EXPECT_TRUE(Contains(Translate("#define A B\n#define B C\n#define C B\n", "c = A;"), "error"));
}

TEST(HLSLParser, MacrosMultiplyingInSize)
{
    std::string macros;
    std::string conditions;
    for (int i = 0; i < 30; i++)
    {
        auto const next = "A" + std::to_string(i + 1);
        macros += "#define A" + std::to_string(i) + " " + next + " + " + next + "\n";
        conditions += "#define A" + std::to_string(i) + " " + next;
        for (int j = 0; j < 50; j++)
        {
            conditions += "||" + next;
        }
        conditions += "\n";
    }
    EXPECT_TRUE(Contains(Translate(macros + "#define A30 1.0\n", "c = A0;"), "error"));
    EXPECT_TRUE(Contains(Translate(conditions + "#if A0\n#endif\n", "c = 1.0;"), "error"));
}

TEST(HLSLParser, DeepNesting)
{
    auto const repeat = [](const std::string& text, int count) {
        std::string result;
        for (int i = 0; i < count; i++)
        {
            result += text;
        }
        return result;
    };
    auto const nested = [&repeat](const std::string& begin, const std::string& end, int count) {
        return "c = " + repeat(begin, count) + "1.0" + repeat(end, count) + ";";
    };

    EXPECT_FALSE(Contains(Translate("", nested("(", ")", 100)), "error"));
    EXPECT_FALSE(Contains(Translate("", nested("1.0 + ", "", 400)), "error"));
    for (int const count : {3000, 100000})
    {
        EXPECT_TRUE(Contains(Translate("", nested("(", ")", count)), "error"));
        EXPECT_TRUE(Contains(Translate("", nested("sin(", ")", count)), "error"));
        EXPECT_TRUE(Contains(Translate("", nested("-", "", count)), "error"));
        EXPECT_TRUE(Contains(Translate("", nested("(true ? ", " : 0.0)", count)), "error"));
        EXPECT_TRUE(Contains(Translate("", nested("true ? 1.0 : ", "", count)), "error"));
        EXPECT_TRUE(Contains(Translate("", nested("1.0 + ", "", count)), "error"));
        EXPECT_TRUE(Contains(Translate("", nested("c = ", "", count)), "error"));
        EXPECT_TRUE(Contains(Translate("", repeat("{", count) + "c = 1.0;" + repeat("}", count)), "error"));
        EXPECT_TRUE(Contains(Translate("", repeat("if (true) ", count) + "c = 1.0;"), "error"));
    }

    // Many small expressions next to each other are no problem.
    EXPECT_FALSE(Contains(Translate("", "c = 0.0;" + repeat("c += sin(1.0 + 2.0) + max(1.0 + 2.0, 3.0 * 4.0);\n", 3000)), "error"));
}

TEST(HLSLParser, ImpossibleConstants)
{
    for (const auto* value : {"5/0", "5%0", "(-2147483647-1)/(-1)", "(-2147483647-1)%(-1)", "2147483647*2", "5.0%0.0", "Q", "R"})
    {
        std::string const constant(value);
        std::string const globals = "const int N; const int Q = Q + 1; const int R = R; const int A = " + constant + ";\n";
        // Only has to come back, the shader itself can't work.
        Translate(globals, "float x[" + constant + "]; c = 1;");
        Translate(globals, "float x[A]; c = 1;");
        Translate(globals, "c = pow(uv.x, " + constant + ");");
        Translate(globals, "float x[N]; c = pow(uv.x, N);");
    }

    // Would be 2^60 steps.
    std::string globals = "const int A0 = 1;\n";
    for (int i = 1; i < 60; i++)
    {
        globals += "const int A" + std::to_string(i) + " = A" + std::to_string(i - 1) + " + A" + std::to_string(i - 1) + ";\n";
    }
    Translate(globals, "float x[A59]; c = 1;");
}

TEST(HLSLParser, ConstantValues)
{
    EXPECT_TRUE(Contains(Translate("const int A = 7 / 2; const int B = A * 2 - 9 % 5;", "float x[B]; x[0] = 1; c = x[0];"), "x[2]"));
}

TEST(HLSLParser, DivisionByMinusOne)
{
    EXPECT_TRUE(Contains(Translate("", "int i = uv.x; c = i / -1;"), "(-(i))"));
    EXPECT_TRUE(Contains(Translate("", "int i = uv.x; c = i % -1;"), "(0 * (i))"));
    EXPECT_FALSE(Contains(Translate("", "c = uv.x / -1;"), "(-("));
}

TEST(HLSLParser, LoopVariableAfterTheLoop)
{
    // Shader model 3 keeps the variable until the end of the surrounding block.
    auto const used = Translate("", "for (int i = 0; i < 3; i++) { c += uv.x; } c *= i;");
    EXPECT_FALSE(Contains(used, "error"));
    EXPECT_TRUE(Contains(used, "for (; "));

    // Not used afterwards: nothing changes.
    EXPECT_TRUE(Contains(Translate("", "for (int i = 0; i < 3; i++) { c += i; }"), "for (int i = "));

    // The most recent variable counts, not the one hidden by the loop.
    auto const hidden = Translate("", "float i = 5; for (int i = 0; i < 3; i++) { c += i; } c *= i;");
    EXPECT_TRUE(Contains(hidden, "i_loop1 < 3"));
    EXPECT_TRUE(Contains(hidden, "i_loop1)"));

    // Two loops, both used later.
    auto const twice = Translate("", "for (int i = 0; i < 3; i++) { c += 1; } c *= i; for (int i = 0; i < 4; i++) { c += 1; } c *= i;");
    EXPECT_FALSE(Contains(twice, "error"));
    EXPECT_TRUE(Contains(twice, "i_loop1 < 4"));

    // Outside of the surrounding block, the variable is gone.
    EXPECT_TRUE(Contains(Translate("", "{ for (int i = 0; i < 3; i++) { c += 1; } } c *= i;"), "error"));
}

TEST(HLSLParser, ComparisonOfDifferentTypes)
{
    EXPECT_TRUE(Contains(Translate("", "float3 v = uv.xyx; c = dot((v > 0.5) > 0, 1);"), "greaterThan(ivec3 (greaterThan("));
    EXPECT_TRUE(Contains(Translate("", "int3 k = uv.xyx * 9; c = dot(k > 0.5, 1);"), "greaterThan(vec3 (k), vec3 ("));
    EXPECT_TRUE(Contains(Translate("", "float3 v = uv.xyx; c = dot(v > uv, 1);"), "greaterThan(vec2 (v), uv)"));
}

TEST(HLSLParser, RowAssignment)
{
    auto const result = Translate("", "float2x2 m; m[0] = uv; m[1] = 1; m[1] *= 2; c = m[0].x;");
    EXPECT_FALSE(Contains(result, "error"));
    EXPECT_TRUE(Contains(result, "set_matrix_row0(m, 0, uv)"));
    EXPECT_FALSE(Contains(result, "matrix_row0(m,0) ="));
}

TEST(HLSLParser, ArrayFilledWithVectors)
{
    auto const result = Translate("", "float a[4] = {uv, uv * 2}; c = a[3];");
    EXPECT_TRUE(Contains(result, "float(uv.x), float(uv.y), float("));
}

TEST(HLSLParser, ModuloAssignment)
{
    EXPECT_TRUE(Contains(Translate("", "float2 v = uv; v %= 0.5; c = v.x;"), "(v = fmod_dx0(v, vec2 ("));
    EXPECT_TRUE(Contains(Translate("", "int i = 7; i %= 4; c = i;"), "(i = (i % 4))"));
}

TEST(HLSLParser, FrexpAndFwidth)
{
    auto const result = Translate("", "float3 e; float3 v = frexp(uv.xyx, e); c = v.x + e.y;");
    EXPECT_FALSE(Contains(result, "error"));
    EXPECT_TRUE(Contains(result, "frexp_dx0((uv).xyx, e)"));

    // The exponent can be a whole number.
    EXPECT_TRUE(Contains(Translate("", "int e; c = frexp(uv.x, e);"), "frexp_dx0((uv).x, e)"));

    // The result has as many values as the parameter.
    EXPECT_TRUE(Contains(Translate("", "float3 v = 2 * fwidth(uv.xyx); c = v.x;"), "vec3 (2)"));
}

TEST(HLSLParser, VolumeSampleOfFlatTexture)
{
    EXPECT_TRUE(Contains(Translate("sampler2D sampler_a;", "c = tex3D(sampler_a, float3(uv, 1)).x;"), "texture(sampler_a, ("));
}

TEST(HLSLParser, VariableNamedLikeFunction)
{
    auto const result = Translate("", "float2 sincos = float2(sin(1.0), cos(1.0)); c = 7 * sincos.x;");
    EXPECT_FALSE(Contains(result, "error"));
    EXPECT_FALSE(Contains(result, "sincos0"));
}

TEST(HLSLParser, FunctionNamedLikeBuiltIn)
{
    // The function of the shader is used, not the built-in one.
    auto const result = Translate("float saturate(float x) { return clamp(x, 0.0, 0.5); }", "c = saturate(uv.x);");
    EXPECT_TRUE(Contains(result, "float saturate_user("));
    EXPECT_TRUE(Contains(result, "saturate_user((uv).x)"));

    // GLSL has its own lessThan() with another result.
    EXPECT_TRUE(Contains(Translate("float lessThan(float2 a, float2 b) { return 1; }", "c = lessThan(uv, uv);"), "float lessThan0("));
}

TEST(HLSLParser, MoreBuiltInFunctions)
{
    auto const result = Translate("", "float3 v = radians(float3(180, 90, 0)) + trunc(uv.xyx) + degrees(uv.x); c = v.x;");
    EXPECT_FALSE(Contains(result, "error"));
    EXPECT_TRUE(Contains(result, "radians(vec3"));
    EXPECT_TRUE(Contains(result, "trunc("));

    // A texture can be read with its derivatives.
    EXPECT_TRUE(Contains(Translate("sampler3D sampler_a;", "c = tex3D(sampler_a, uv.x, uv.y, 1).x;"), "textureGrad(sampler_a, vec3 ("));
    EXPECT_TRUE(Contains(Translate("sampler2D sampler_a;", "c = tex2D(sampler_a, uv, uv, uv).x;"), "textureGrad(sampler_a, "));
}

TEST(HLSLParser, ConditionWithVectors)
{
    EXPECT_TRUE(Contains(Translate("", "float4 v = uv.xyxy; v = (v == 0.0 ? 1.0 : v); c = v.x;"), ", vec4 (1.0), v )") ||
                Contains(Translate("", "float4 v = uv.xyxy; v = (v == 0.0 ? 1.0 : v); c = v.x;"), ", vec4 (float(1)), v )"));
    EXPECT_FALSE(Contains(Translate("", "float2 v = uv > 0.5 ? 1 : 0; c = v.y;"), "error"));
    EXPECT_FALSE(Contains(Translate("", "c = (uv.x <= 0).x;"), ").x);"));
}

TEST(HLSLParser, StructureFromFunction)
{
    auto const result = Translate("struct Ray { float3 o; float3 d; }; Ray Get() { Ray r; r.o = 0; r.d = 1; return r; }", "Ray ray = Get(); c = ray.d.x;");
    EXPECT_TRUE(Contains(result, "Ray ray = Get()"));
}

TEST(HLSLParser, NestedArrayValues)
{
    auto const result = Translate("static float2 ofs[] = {{0,0},{1,0}};", "c = ofs[1].x;");
    EXPECT_TRUE(Contains(result, "vec2 ofs[2]"));
    EXPECT_TRUE(Contains(result, "vec2(0, 0), vec2(1, 0)"));
    EXPECT_FALSE(Contains(Translate("", "float a[] = {1, 2, 3}; c = a[2];"), "error"));
}

TEST(HLSLParser, ConstructorAsStatement)
{
    EXPECT_FALSE(Contains(Translate("", "float2(uv.x + 1, 2); c = 1;"), "error"));
}

TEST(HLSLParser, NameWithTwoUnderscores)
{
    auto const result = Translate("", "float a__0 = 1; c = a__0;");
    EXPECT_FALSE(Contains(result, "a__0"));
    EXPECT_TRUE(Contains(result, "a_u_0"));
}

TEST(HLSLParser, MacroStartingWithParentheses)
{
    auto const result = Translate("#define wave(x) (sin(x) + 1.) / 2.\n", "c = wave(\n uv.x * 2\n );");
    EXPECT_FALSE(Contains(result, "error"));
    EXPECT_FALSE(Contains(Translate("#define both (1. + 2.) * (3. + 4.)\n", "c = both;"), "error"));
}

TEST(HLSLParser, ArrayOfStructures)
{
    std::string const structure = "struct S { float3 a; float b; };";

    // Crashed with a division by zero.
    auto const nested = Translate(structure, "S s[2] = {{float3(1, 2, 3), 4}, {float3(5, 6, 7), 8}}; c = s[1].b;");
    EXPECT_FALSE(Contains(nested, "error"));
    EXPECT_TRUE(Contains(nested, "S[]( S(vec3"));
    EXPECT_TRUE(Contains(nested, "), S(vec3"));

    EXPECT_TRUE(Contains(Translate(structure, "S t; S s[2] = {t, t}; c = s[1].b;"), "S[]( t, t )"));
    EXPECT_TRUE(Contains(Translate(structure + "static S s[] = {{float3(1, 2, 3), 4}, {float3(5, 6, 7), 8}};", "c = s[1].b;"), "S s[2]"));

    // Values which don't fit are refused by the shader compiler, but must not crash.
    Translate(structure, "S s[2] = {1, 2, 3}; c = 1;");
    Translate("struct E {};", "E e[2] = {1, 2}; c = 1;");
}

TEST(HLSLParser, NestedAssignmentsInTarget)
{
    auto const nest = [](const std::string& before, const std::string& after, int levels) {
        std::string target = "0";
        for (int i = 0; i < levels; ++i)
        {
            target = before + target + after;
        }
        return target;
    };

    // Each level doubles the code, so 40 levels never ended.
    EXPECT_EQ(Translate("", "int x[4]; x[0] = 0; " + nest("x[", "] %= 2", 40) + "; c = 1;"), "parse error");
    EXPECT_EQ(Translate("", "float2x2 m = 1; " + nest("(m[", "] += 1).x", 40) + "; c = 1;"), "parse error");
    EXPECT_FALSE(Contains(Translate("", "int x[4]; x[0] = 0; " + nest("x[", "] %= 2", 2) + "; c = 1;"), "error"));

    // Many of them side by side or on the right side are no problem.
    std::string many = "float a = 5; float2x2 m = 1; ";
    for (int i = 0; i < 100; ++i)
    {
        many += "a %= 3; m[1] += a; ";
    }
    EXPECT_FALSE(Contains(Translate("", many + "a %= a %= a %= a %= a %= a %= 3; c = a;"), "error"));
// Issue #1043: the comma operator in the increment part of a for loop
// was rejected with "expected ')'".
}

TEST(HLSLParser, ForLoopIncrementWithCommaOperator)
{
    EXPECT_TRUE(ParseHLSL(
        "float4 PS(float4 position : TEXCOORD0) : COLOR0 {\n"
        "  int j = 100;\n"
        "  float sum = 0.0;\n"
        "  for (int i = 0; i < 10; i++, j++) { sum += j; }\n"
        "  return float4(sum, 0, 0, 1);\n"
        "}\n"
    ));
}

TEST(HLSLParser, ForLoopIncrementWithCommaOperatorGeneratesGLSL)
{
    const char* code =
        "float4 PS(float4 position : TEXCOORD0) : COLOR0 {\n"
        "  int j = 100;\n"
        "  int k = 0;\n"
        "  float sum = 0.0;\n"
        "  for (int i = 0; i < 10; i++, j++, k += 2) { sum += j + k; }\n"
        "  return float4(sum, 0, 0, 1);\n"
        "}\n";

    M4::Allocator allocator;
    M4::HLSLTree tree(&allocator);
    M4::HLSLParser parser(&allocator, &tree);
    ASSERT_TRUE(parser.Parse("test.hlsl", code, strlen(code)));

    M4::GLSLGenerator generator;
    ASSERT_TRUE(generator.Generate(&tree, M4::GLSLGenerator::Target_FragmentShader,
                                   M4::GLSLGenerator::Version_330, "PS"));
    std::string glsl = generator.GetResult();
    EXPECT_NE(glsl.find("(((i++), (j++)), (k += 2))) {"), std::string::npos) << glsl;
}


namespace {

// A locale with a comma as the decimal point, like German, without relying on named system locales.
struct CommaDecimalPoint : std::numpunct<char>
{
    char do_decimal_point() const override
    {
        return ',';
    }
};

} // namespace

// Float literals in the generated GLSL must always use a decimal point, whatever the application's locale is.
TEST(HLSLParser, FormatFloatIgnoresGlobalLocale)
{
    const std::locale previous = std::locale::global(std::locale(std::locale::classic(), new CommaDecimalPoint));

    char buffer[64];
    M4::String_FormatFloat(buffer, sizeof(buffer), 1234.5f);
    const std::string formatted(buffer);
    M4::String_FormatFloat(buffer, sizeof(buffer), -0.25f);
    const std::string negative(buffer);
    M4::String_FormatFloat(buffer, sizeof(buffer), 1.0e-5f);
    const std::string small(buffer);

    std::locale::global(previous);

    EXPECT_EQ(formatted, "float(1234.5)");
    EXPECT_EQ(negative, "float(-0.25)");
    EXPECT_EQ(small, "float(1e-05)");
}
