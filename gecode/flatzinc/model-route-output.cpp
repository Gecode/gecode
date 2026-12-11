/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
 *
 *  Permission is hereby granted, free of charge, to any person obtaining
 *  a copy of this software and associated documentation files (the
 *  "Software"), to deal in the Software without restriction, including
 *  without limitation the rights to use, copy, modify, merge, publish,
 *  distribute, sublicense, and/or sell copies of the Software, and to
 *  permit persons to whom the Software is furnished to do so, subject to
 *  the following conditions:
 *
 *  The above copyright notice and this permission notice shall be
 *  included in all copies or substantial portions of the Software.
 *
 *  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 *  EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 *  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 *  NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
 *  LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
 *  OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
 *  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

#include <gecode/flatzinc/model-route-internal.hh>
#include <gecode/flatzinc/variable-slots.hh>
#include <array>
#include <charconv>
#include <cmath>
#include <memory>
#include <string>

namespace Gecode::FlatZinc {

    using namespace ModelRouteDetail;

    namespace {

        /// The shortest FlatZinc float literal that reads back as \a value
        std::string
        float_literal(double value) {
            // MiniZinc spells the infinities as infinity; NaN has no literal
            if (std::isinf(value))
                return value > 0 ? "infinity" : "-infinity";
            if (std::isnan(value))
                return "nan";
            // Enough for the shortest round-trip form of any double
            std::array<char, 32> buffer;
            const std::to_chars_result result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
            std::string literal(buffer.data(), result.ptr);
            // A FlatZinc float needs a fraction, also before an exponent
            if (!literal.contains('.')) {
                const std::size_t exponent = literal.find('e');
                literal.insert(exponent == std::string::npos ? literal.size() : exponent, ".0");
            }
            return literal;
        }

        std::unique_ptr<AST::Node>
        clone_output_node(AST::Node* node) {
            int integer;
            double floating;
            if (node->is_int(integer))
                return std::unique_ptr<AST::Node>(new AST::IntLit(integer));
            if (node->is_int_var())
                return std::unique_ptr<AST::Node>(new AST::IntVar(node->get_int_var()));
            if (node->is_bool_var())
                return std::unique_ptr<AST::Node>(new AST::BoolVar(node->get_bool_var()));
            if (node->is_bool())
                return std::unique_ptr<AST::Node>(new AST::BoolLit(node->get_bool()));
            if (node->is_array()) {
                std::unique_ptr<AST::Array> copy = std::make_unique<AST::Array>();
                AST::Array* array = node->get_array();
                copy->a.reserve(array->a.size());
                for (AST::Node* element : array->a) {
                    std::unique_ptr<AST::Node> cloned = clone_output_node(element);
                    copy->a.push_back(cloned.get());
                    (void)cloned.release();
                }
                return std::unique_ptr<AST::Node>(copy.release());
            }
            if (node->is_set()) {
                AST::SetLit* set = node->get_set();
                if (set->interval)
                    return std::unique_ptr<AST::Node>(new AST::SetLit(set->min, set->max));
                return std::unique_ptr<AST::Node>(new AST::SetLit(set->s));
            }
#ifdef GECODE_HAS_SET_VARS
            if (node->is_set_var())
                return std::unique_ptr<AST::Node>(new AST::SetVar(node->get_set_var()));
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (node->is_float_var())
                return std::unique_ptr<AST::Node>(new AST::FloatVar(node->get_float_var()));
#endif
            if (node->is_float(floating))
                return std::unique_ptr<AST::Node>(new AST::FloatLit(floating));
            if (node->is_string())
                return std::unique_ptr<AST::Node>(new AST::String(node->get_string()));
            throw FlatZinc::Error("Model FlatZinc output", "unsupported output expression");
        }

        template <class IntValue, class BoolValue, class FloatValue, class SetValue>
        void
        print_output_value(std::ostream& out, AST::Node* node, IntValue int_value, BoolValue bool_value,
                           FloatValue float_value, SetValue set_value) {
            int integer;
            if (node->is_int(integer)) {
                out << integer;
            } else if (node->is_int_var()) {
                out << int_value(node->get_int_var());
            } else if (node->is_bool_var()) {
                out << (bool_value(node->get_bool_var()) ? "true" : "false");
            } else if (node->is_bool()) {
                out << (node->get_bool() ? "true" : "false");
            } else if (node->is_array()) {
                AST::Array* array = node->get_array();
                out << "[";
                for (std::size_t i = 0; i < array->a.size(); i++) {
                    print_output_value(out, array->a[i], int_value, bool_value, float_value, set_value);
                    if (i + 1 < array->a.size())
                        out << ", ";
                }
                out << "]";
            } else if (node->is_set()) {
                AST::SetLit* set = node->get_set();
                if (set->interval) {
                    out << set->min << ".." << set->max;
                } else {
                    out << "{";
                    for (std::size_t i = 0; i < set->s.size(); i++) {
                        if (i != 0)
                            out << ", ";
                        out << set->s[i];
                    }
                    out << "}";
                }
#ifdef GECODE_HAS_SET_VARS
            } else if (node->is_set_var()) {
                IntSet value = set_value(node->get_set_var());
                if (value.ranges() == 0) {
                    out << "{}";
                } else if (value.ranges() == 1) {
                    out << value.min(0) << ".." << value.max(0);
                } else {
                    IntSetValues values(value);
                    out << "{" << values.val();
                    ++values;
                    for (; values(); ++values)
                        out << ", " << values.val();
                    out << "}";
                }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            } else if (node->is_float_var()) {
                const FloatVal interval = float_value(node->get_float_var());
                const FloatNum value =
                    interval.singleton() ? interval.min() : (interval < 0.0 ? interval.max() : interval.min());
                out << float_literal(value);
#endif
            } else {
                double floating;
                if (node->is_float(floating)) {
                    out << float_literal(floating);
                } else if (node->is_string()) {
                    const std::string string = node->get_string();
                    for (std::size_t i = 0; i < string.size(); i++) {
                        if ((string[i] == '\\') && (i + 1 < string.size())) {
                            switch (string[++i]) {
                            case 'n':
                                out << "\n";
                                break;
                            case '\\':
                                out << "\\";
                                break;
                            case 't':
                                out << "\t";
                                break;
                            default:
                                out << "\\" << string[i];
                                break;
                            }
                        } else {
                            out << string[i];
                        }
                    }
                }
            }
        }

    } // namespace

    void
    ModelRoute::print_pipeline(std::ostream& out) const {
        out << "%%%mzn-model-pipeline: O" << static_cast<unsigned int>(compiled.level());
        for (const std::string& pass : compiled.pass_names())
            out << " " << pass;
        out << " operations=" << compiled.operation_count();
        out << " common_operations=" << compiled.report().common_operations;
        out << '\n' << std::flush;
    }

    namespace {

        /// The output dependency slot of each variable occurrence, per family
        struct OutputOccurrences {
            std::vector<std::uint32_t> family[4];

            std::vector<std::uint32_t>&
            operator[](VariableFamily f) {
                return family[static_cast<std::size_t>(f)];
            }
            const std::vector<std::uint32_t>&
            operator[](VariableFamily f) const {
                return family[static_cast<std::size_t>(f)];
            }
        };

        /// Record an occurrence of declaration \a source of family \a f
        void
        record_output_occurrence(VariableSlots& declaration_slots, OutputOccurrences& occurrences, VariableFamily f,
                                 int source, const char* message) {
            const int slot = declaration_slots.slot(f, source);
            if (slot < 0)
                throw FlatZinc::Error("Model FlatZinc output", message);
            occurrences[f].push_back(static_cast<std::uint32_t>(slot));
        }

        /// Check the output expression \a node and record its variable occurrences
        void
        collect_output_occurrences(AST::Node* node, VariableSlots& declaration_slots, OutputOccurrences& occurrences) {
            if (node->is_int_var()) {
                record_output_occurrence(declaration_slots, occurrences, VariableFamily::Int, node->get_int_var(),
                                         "invalid integer output variable");
            } else if (node->is_bool_var()) {
                record_output_occurrence(declaration_slots, occurrences, VariableFamily::Bool, node->get_bool_var(),
                                         "invalid Boolean output variable");
#ifdef GECODE_HAS_FLOAT_VARS
            } else if (node->is_float_var()) {
                record_output_occurrence(declaration_slots, occurrences, VariableFamily::Float, node->get_float_var(),
                                         "invalid float output variable");
#endif
#ifdef GECODE_HAS_SET_VARS
            } else if (node->is_set_var()) {
                record_output_occurrence(declaration_slots, occurrences, VariableFamily::Set, node->get_set_var(),
                                         "invalid set output variable");
#endif
            } else if (node->is_array()) {
                for (AST::Node* element : node->get_array()->a)
                    collect_output_occurrences(element, declaration_slots, occurrences);
            } else {
                double floating;
                if (!(node->is_int() || node->is_bool() || node->is_set() || node->is_float(floating) ||
                      node->is_string()))
                    throw FlatZinc::Error("Model FlatZinc output", "unsupported output expression");
            }
        }

        /// The variables \a refs of the declarations \a sources, in order
        template <class Ref>
        std::vector<Ref>
        output_dependencies(const std::vector<Ref>& refs, const std::vector<int>& sources) {
            std::vector<Ref> dependencies;
            dependencies.reserve(sources.size());
            for (int source : sources)
                dependencies.push_back(refs[static_cast<std::size_t>(source)]);
            return dependencies;
        }

    } // namespace

    void
    record_model_output(Model& model, const AST::Array* output_items, const std::vector<IntRef>& ints,
                        const std::vector<BoolRef>& bools
#ifdef GECODE_HAS_FLOAT_VARS
                        ,
                        const std::vector<FloatRef>& floats
#endif
#ifdef GECODE_HAS_SET_VARS
                        ,
                        const std::vector<SetRef>& sets
#endif
    ) {
#ifndef GECODE_HAS_FLOAT_VARS
        const std::vector<int> floats;
#endif
#ifndef GECODE_HAS_SET_VARS
        const std::vector<int> sets;
#endif
        std::shared_ptr<AST::Array> output = std::make_shared<AST::Array>();
        if (output_items != nullptr) {
            output->a.reserve(output_items->a.size());
            for (AST::Node* node : output_items->a) {
                std::unique_ptr<AST::Node> cloned = clone_output_node(node);
                output->a.push_back(cloned.get());
                (void)cloned.release();
            }
        }
        VariableSlots declaration_slots(ints.size(), bools.size(), sets.size(), floats.size());
        OutputOccurrences occurrences;
        for (AST::Node* node : output->a)
            collect_output_occurrences(node, declaration_slots, occurrences);
        output_callback(
            model, "flatzinc-output",
            {output_dependencies(ints, declaration_slots.sources(VariableFamily::Int)),
             output_dependencies(bools, declaration_slots.sources(VariableFamily::Bool))
#ifdef GECODE_HAS_FLOAT_VARS
                 ,
             output_dependencies(floats, declaration_slots.sources(VariableFamily::Float))
#endif
#ifdef GECODE_HAS_SET_VARS
                 ,
             output_dependencies(sets, declaration_slots.sources(VariableFamily::Set))
#endif
            },
            [output = std::move(output), occurrences = std::move(occurrences)](ModelOutputContext& context) {
                if (output->a.empty())
                    return;
                std::size_t next[4] = {0, 0, 0, 0};
                const auto& int_occurrences = occurrences[VariableFamily::Int];
                const auto& bool_occurrences = occurrences[VariableFamily::Bool];
                const auto& float_occurrences = occurrences[VariableFamily::Float];
                const auto& set_occurrences = occurrences[VariableFamily::Set];
                for (AST::Node* node : output->a)
                    print_output_value(
                        context.stream(), node, [&](int) { return context.int_value(int_occurrences[next[0]++]); },
                        [&](int) { return context.bool_value(bool_occurrences[next[1]++]); },
                        [&](int) {
#ifdef GECODE_HAS_FLOAT_VARS
                            return context.float_value(float_occurrences[next[3]++]);
#else
                            (void)float_occurrences;
                            return FloatVal(0.0);
#endif
                        },
                        [&](int) {
#ifdef GECODE_HAS_SET_VARS
                            return context.set_value(set_occurrences[next[2]++]);
#else
                            (void)set_occurrences;
                            return IntSet::empty;
#endif
                        });
            });
    }

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
