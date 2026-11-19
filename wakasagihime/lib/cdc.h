// Chinese Dark Chess: utilities
// ----------------------------------

#ifndef CDC_H
#define CDC_H

#include "pcg-cpp-0.98/include/pcg_random.hpp"
#include <iostream>
#include <optional>
#include <random>
#include <regex>
#include <utility>

/*
 * Output streams for your convenience.
 * @global
 */
extern std::ostream &info;  // **Answers go here!**
extern std::ostream &error; // This is stderr
extern std::ostream &debug; // This is also stderr

/*
 * Pseudo-random number generator provided by PCG.
 * @global
 */
extern pcg32 rng;

/*
 * Vector syntax sugar so we can do `vec << stuff, more_stuff`
 */
template<typename T>
std::vector<T> &operator<<(std::vector<T> &v, const T &item)
{
    v.push_back(item);
    return v;
}
template<typename T>
std::vector<T> &operator,(std::vector<T> &v, const T &item)
{
    v.push_back(item);
    return v;
}

/*
 * Fast random sampling from vectors
 */
template<typename T>
T pop_at(std::vector<T> &v, typename std::vector<T>::size_type n)
{
    T thing = std::move_if_noexcept(v[n]);
    v[n]    = std::move_if_noexcept(v.back());
    v.pop_back();
    return thing;
}

template<typename T>
std::optional<T> sample_remove(std::vector<T> &v)
{
    if (v.empty()) {
        return {};
    }
    return pop_at(v, rng(v.size()));
}

template<typename T>
std::optional<T> sample_remove_if(std::vector<T> &v, bool (*pred)(T))
{
    size_t chosen = 0;
    size_t count  = 0;
    bool found    = false;

    for (size_t i = 0; i < v.size(); i += 1) {
        if (!pred(v[i])) {
            continue;
        }

        count += 1;
        if (rng(count) == 0) {
            chosen = i;
            found  = true;
        }
    }

    if (!found) {
        return {};
    }
    return pop_at(v, chosen);
}

/*
 * @internal
 */
std::vector<std::string> split_fen(const std::string &fen);

#endif