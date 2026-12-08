#ifndef INTEGER_SUM_WRITER_HPP
#define INTEGER_SUM_WRITER_HPP

#include <any>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// Writes c1·t1 + … + cn·tn + c0 as a term over `add`, `subtract` and `multiply`: terms with a positive coefficient
// first, each later term added or subtracted by its sign, a coefficient of ±1 left out, and a constant of 0 left out.
template<typename IMakeLiteral>
struct integer_sum_writer {
    integer_sum_writer(IMakeLiteral& make_literal, const type* integer_type,
                       std::shared_ptr<const function_definition> add,
                       std::shared_ptr<const function_definition> subtract,
                       std::shared_ptr<const function_definition> multiply);
    term write_sum(std::vector<std::pair<integer, term>> summands, integer constant) const;
private:
    term write_literal(integer value) const;
    term write_call(const std::shared_ptr<const function_definition>& definition, term left, term right) const;

    IMakeLiteral& make_literal_;
    const type* integer_type_;
    std::shared_ptr<const function_definition> add_;
    std::shared_ptr<const function_definition> subtract_;
    std::shared_ptr<const function_definition> multiply_;
};

#define INTEGER_SUM_WRITER_TEMPLATE template<typename IMakeLiteral>
#define INTEGER_SUM_WRITER integer_sum_writer<IMakeLiteral>

INTEGER_SUM_WRITER_TEMPLATE
INTEGER_SUM_WRITER::integer_sum_writer(IMakeLiteral& make_literal, const type* integer_type,
                                       std::shared_ptr<const function_definition> add,
                                       std::shared_ptr<const function_definition> subtract,
                                       std::shared_ptr<const function_definition> multiply)
    : make_literal_(make_literal)
    , integer_type_(integer_type)
    , add_(std::move(add))
    , subtract_(std::move(subtract))
    , multiply_(std::move(multiply)) {}

INTEGER_SUM_WRITER_TEMPLATE
term INTEGER_SUM_WRITER::write_sum(std::vector<std::pair<integer, term>> summands, integer constant) const {
    std::vector<std::pair<integer, term>> ordered;
    for (std::pair<integer, term>& summand : summands)
        if (summand.first > 0) ordered.push_back(std::move(summand));
    for (std::pair<integer, term>& summand : summands)
        if (summand.first < 0) ordered.push_back(std::move(summand));
    if (ordered.empty()) return write_literal(constant);
    term sum = ordered.front().first == 1 ? ordered.front().second
                                          : write_call(multiply_, write_literal(ordered.front().first),
                                                       ordered.front().second);
    for (size_t index = 1; index < ordered.size(); ++index) {
        const integer magnitude = abs(ordered[index].first);
        term scaled = magnitude == 1 ? ordered[index].second
                                     : write_call(multiply_, write_literal(magnitude), ordered[index].second);
        sum = write_call(ordered[index].first > 0 ? add_ : subtract_, std::move(sum), std::move(scaled));
    }
    if (constant == 0) return sum;
    return write_call(constant > 0 ? add_ : subtract_, std::move(sum), write_literal(abs(constant)));
}

INTEGER_SUM_WRITER_TEMPLATE
term INTEGER_SUM_WRITER::write_literal(integer value) const {
    std::shared_ptr<const function_definition> literal =
        make_literal_.make_literal(integer_type_, std::any(std::move(value)));
    return term{.content = term::call{.definition = std::move(literal), .children = {}}};
}

INTEGER_SUM_WRITER_TEMPLATE
term INTEGER_SUM_WRITER::write_call(const std::shared_ptr<const function_definition>& definition, term left,
                                    term right) const {
    return term{.content = term::call{.definition = definition, .children = {std::move(left), std::move(right)}}};
}

#undef INTEGER_SUM_WRITER_TEMPLATE
#undef INTEGER_SUM_WRITER

#endif
