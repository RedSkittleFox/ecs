#pragma once

#include <string>
#include <memory>
#include <format>

struct component_0
{
    int v;
};

struct component_1
{
    std::string v = "test";
};

struct component_2
{
    std::unique_ptr<int> v;
};

// formatter for component_0
template<class CharT>
struct std::formatter<component_0, CharT> {
    constexpr auto parse(std::basic_format_parse_context<CharT>& pc) {
        return pc.begin(); // no extra specs
    }
    template<class Ctx>
    auto format(const component_0& c, Ctx& ctx) const {
        return std::format_to(ctx.out(), "component_0{{v={}}}", c.v);
    }
};

// formatter for component_1
template<class CharT>
struct std::formatter<component_1, CharT> {
    constexpr auto parse(std::basic_format_parse_context<CharT>& pc) {
        return pc.begin();
    }
    template<class Ctx>
    auto format(const component_1& c, Ctx& ctx) const {
        return std::format_to(ctx.out(), "component_1{{v=\"{}\"}}", c.v);
    }
};

// formatter for component_2
template<class CharT>
struct std::formatter<component_2, CharT> {
    constexpr auto parse(std::basic_format_parse_context<CharT>& pc) {
        return pc.begin();
    }
    template<class Ctx>
    auto format(const component_2& c, Ctx& ctx) const {
        if (c.v) {
            return std::format_to(ctx.out(), "component_2{{v={}}}", *c.v);
        } else {
            return std::format_to(ctx.out(), "component_2{{v=null}}");
        }
    }
};