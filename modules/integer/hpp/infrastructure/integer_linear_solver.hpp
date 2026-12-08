#ifndef INTEGER_LINEAR_SOLVER_HPP
#define INTEGER_LINEAR_SOLVER_HPP

#include <optional>
#include <vector>
#include <boost/multiprecision/cpp_int.hpp>

// Solves a linear system exactly, by Gaussian elimination over the rationals. Each equation is its coefficients
// followed by its right-hand side. Returns one solution, with every free unknown 0, or nothing if the system has
// none.
struct integer_linear_solver {
    using rational = boost::multiprecision::cpp_rational;

    std::optional<std::vector<rational>> solve_linear(std::vector<std::vector<rational>> equations) const;
};

#endif
