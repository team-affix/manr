#include <any>
#include <cstddef>
#include <memory>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/exhaustive_stopper.hpp"
#include "infrastructure/full_collector_chooser.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/richter_manifest.hpp"

namespace {

using manifest_t = richter_manifest<exhaustive_stopper, full_collector_chooser>;

// The whole solver wired by its manifest: after every reduction the kept trace is still what a fresh evaluation of
// the reduced model on the examples gives, record for record.
struct RichterManifestIntegrationTest : public ::testing::Test {
    manifest_t sut;
    std::vector<example> examples;
    std::shared_ptr<const function_definition> model;

    void add_example(std::vector<std::any> inputs, std::any output) {
        examples.push_back(example{.inputs = std::move(inputs), .output = std::move(output)});
    }
    void solve(std::vector<const type*> parameter_types, const type* return_type) {
        model = sut.model_solver_.solve(
            function_signature{.parameter_types = std::move(parameter_types), .return_type = return_type}, examples,
            k_core_default_budget);
        ASSERT_NE(model, nullptr);
    }
    bool same_value(const type* compared, const std::any& left, const std::any& right) {
        if (std::holds_alternative<std::type_index>(compared->content))
            return sut.value_comparer_.compare_values(compared, left, right);
        const function_value& left_function = std::any_cast<const function_value&>(left);
        const function_value& right_function = std::any_cast<const function_value&>(right);
        return left_function.definition == right_function.definition &&
               left_function.captured.size() == right_function.captured.size();
    }
    void expect_trace_is_fresh() {
        trace fresh;
        manifest_t::model_tracer_t fresh_tracer{sut.example_fitter_, fresh, fresh};
        ASSERT_TRUE(fresh_tracer.trace_model(*model, examples, sut.trace_.get_budget()));
        ASSERT_EQ(sut.trace_.get_records().size(), fresh.get_records().size());
        struct compared_t {
            const record* kept;
            const record* fresh;
            const type* output_type;
        };
        std::vector<compared_t> pending;
        const type* const return_type = std::get<function_signature>(model->function_type->content).return_type;
        for (size_t index = 0; index < fresh.get_records().size(); ++index)
            pending.push_back(compared_t{&sut.trace_.get_records()[index], &fresh.get_records()[index], return_type});
        while (!pending.empty()) {
            const compared_t compared = pending.back();
            pending.pop_back();
            EXPECT_TRUE(same_value(compared.output_type, compared.kept->output, compared.fresh->output));
            EXPECT_EQ(compared.kept->steps, compared.fresh->steps);
            ASSERT_EQ(compared.kept->evaluations.size(), compared.fresh->evaluations.size());
            for (size_t index = 0; index < compared.fresh->evaluations.size(); ++index) {
                const evaluation& kept_evaluation = *compared.kept->evaluations[index];
                const evaluation& fresh_evaluation = *compared.fresh->evaluations[index];
                const expression& e = *fresh_evaluation.expression;
                ASSERT_EQ(kept_evaluation.expression.get(), &e);
                ASSERT_EQ(kept_evaluation.records.size(), fresh_evaluation.records.size());
                auto kept_record = kept_evaluation.records.begin();
                for (const auto& [id, fresh_record] : fresh_evaluation.records) {
                    ASSERT_EQ(kept_record->first, id);
                    pending.push_back(
                        compared_t{&kept_record->second, &fresh_record, sut.type_finder_.find_type(e, id)});
                    ++kept_record;
                }
            }
        }
    }
};

}

TEST_F(RichterManifestIntegrationTest, TheTraceIsFreshAfterRootSynthesis) {
    for (int x = -3; x <= 4; ++x)
        add_example({std::any(integer(x))}, std::any(integer(2 * x + 3)));
    solve({sut.integer_type_}, sut.integer_type_);
    expect_trace_is_fresh();
}

TEST_F(RichterManifestIntegrationTest, TheTraceIsFreshAfterReducingTheLookupsArms) {
    for (int op = 0; op <= 1; ++op)
        for (int a = -1; a <= 2; ++a)
            for (int b = -1; b <= 2; ++b)
                add_example({std::any(op == 1), std::any(integer(a)), std::any(integer(b))},
                            std::any(integer(op == 1 ? a + b : a * b)));
    solve({sut.boolean_type_, sut.integer_type_, sut.integer_type_}, sut.integer_type_);
    expect_trace_is_fresh();
}

TEST_F(RichterManifestIntegrationTest, TheTraceIsFreshAfterAMapIsWritten) {
    add_example({std::any(integer_list{})}, std::any(integer_list{}));
    add_example({std::any(integer_list{3})}, std::any(integer_list{7}));
    add_example({std::any(integer_list{1, 2})}, std::any(integer_list{3, 5}));
    add_example({std::any(integer_list{4, -1, 5})}, std::any(integer_list{9, -1, 11}));
    solve({sut.list_type_}, sut.list_type_);
    expect_trace_is_fresh();
}

TEST_F(RichterManifestIntegrationTest, TheTraceIsFreshWhenTheLookupStays) {
    add_example({std::any(integer(0))}, std::any(integer(17)));
    add_example({std::any(integer(1))}, std::any(integer(-4)));
    add_example({std::any(integer(2))}, std::any(integer(250)));
    solve({sut.integer_type_}, sut.integer_type_);
    expect_trace_is_fresh();
}
