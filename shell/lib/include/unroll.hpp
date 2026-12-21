#pragma once

#include <utility>

template <std::size_t... Is, typename Func>
extern constexpr void unroll_impl(Func&& f, std::index_sequence<Is ...>);

template <std::size_t N, typename Func>
extern constexpr void static_for(Func&& f);


// static_for Usage:
// N == number of repeats 
// function inside/templates: static_for<N>([](auto i) { code });
// extra args: static_for<N>([&](auto i) { code });
// anything else: static_for<N>(func);