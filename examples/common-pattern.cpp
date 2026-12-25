/*
 *  Main author:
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

#include <gecode/model/driver.hh>

#include "common-pattern.hh"

#include <fstream>
#include <memory>

using namespace Gecode;

namespace {

    /// Sequence database and restrictions on the patterns to mine
    class CommonPatternOptions : public ModelOptions {
    protected:
        Driver::StringValueOption _sequences;
        Driver::StringValueOption _file;
        Driver::StringValueOption _support;
        Driver::StringValueOption _required;
        Driver::EnumOption<PatternMining::Format> _format;
        Driver::EnumOption<PatternMining::Language> _language;
        Driver::UnsignedIntOption _min_length;
        Driver::BoolOption _motif;
        std::unique_ptr<PatternMining::Database> input;
        std::vector<int> required_items;
        int threshold;

    public:
        explicit CommonPatternOptions(const char* name)
            : ModelOptions(name), _sequences("sequences", "comma-separated sequences over A..Z", "ABCBC,BABC,ABDC"),
              _file("file", "sequence database; one sequence per line", ""),
              _support("support", "minimum supporting sequences, as a percentage", "100"),
              _required("required", "items that must occur, comma-separated letters or IDs", ""),
              _format("format", "database format", PatternMining::Format::LETTERS),
              _language("language", "pattern language", PatternMining::Language::DEFAULT),
              _min_length("min-length", "minimum pattern length", 1),
              _motif("motif", "default language starts with A and ends with C", true), threshold(0) {
            _format.add(PatternMining::Format::LETTERS, "letters");
            _format.add(PatternMining::Format::INTEGERS, "integers");
            _format.add(PatternMining::Format::SPMF, "spmf");
            _language.add(PatternMining::Language::DEFAULT, "default", "use -motif");
            _language.add(PatternMining::Language::NONE, "none");
            _language.add(PatternMining::Language::MOTIF, "motif");
            _language.add(PatternMining::Language::RE10, "re10");
            _language.add(PatternMining::Language::RE14, "re14");
            _language.add(PatternMining::Language::RE2, "re2");
            add(_sequences);
            add(_file);
            add(_format);
            add(_support);
            add(_min_length);
            add(_required);
            add(_language);
            add(_motif);
        }

        /// Validate external input before constructing the model
        void
        read() {
            if (_min_length.value() < 1 || _min_length.value() > Int::Limits::max)
                throw std::invalid_argument("Minimum length must be a positive Gecode integer");
            PatternMining::Sequences sequences;
            const std::string filename(_file.value());
            if (filename.empty()) {
                if (format() != PatternMining::Format::LETTERS)
                    throw std::invalid_argument("Integer and SPMF formats require -file");
                const std::string text(_sequences.value());
                if (text.empty() || text.back() == ',')
                    throw std::invalid_argument("Expected comma-separated nonempty A..Z sequences");
                std::istringstream stream(text);
                std::string sequence;
                while (std::getline(stream, sequence, ','))
                    sequences.push_back(PatternMining::read_sequence(sequence, PatternMining::Format::LETTERS));
            } else {
                std::ifstream stream(filename);
                sequences = PatternMining::read_database(stream, format());
            }
            input = std::make_unique<PatternMining::Database>(sequences);
            threshold = PatternMining::minimum_support(_support.value(), input->ends.size());
            const std::string items(_required.value());
            if (!items.empty()) {
                if (items.back() == ',')
                    throw std::invalid_argument("Empty required item");
                std::istringstream stream(items);
                std::string item;
                while (std::getline(stream, item, ',')) {
                    const std::vector<int> parsed = PatternMining::read_sequence(
                        item, letters() ? PatternMining::Format::LETTERS : PatternMining::Format::INTEGERS);
                    if (parsed.size() != 1)
                        throw std::invalid_argument("Required items must be single letters or IDs");
                    required_items.push_back(parsed[0]);
                }
            }
        }

        const PatternMining::Database&
        database() const {
            return *input;
        }
        const std::vector<int>&
        required() const {
            return required_items;
        }
        int
        support() const {
            return threshold;
        }
        int
        min_length() const {
            return static_cast<int>(_min_length.value());
        }
        PatternMining::Format
        format() const {
            return _format.value();
        }
        bool
        letters() const {
            return format() == PatternMining::Format::LETTERS;
        }
        PatternMining::Language
        language() const {
            const auto selected = _language.value();
            if (selected == PatternMining::Language::DEFAULT)
                return _motif.value() ? PatternMining::Language::MOTIF : PatternMining::Language::NONE;
            return selected;
        }
    };

    /// Search engines
    constexpr int SEARCH_BAB = 0;
    constexpr int SEARCH_DFS = 1;

    /// Print the items of \a pattern, as letters if \a letters holds
    void
    print_items(std::ostream& os, const OpenIntVarList& pattern, bool letters) {
        for (int i = 0; i < pattern.known_length(); i++) {
            if (i && !letters)
                os << ' ';
            if (pattern[i].assigned()) {
                const int item = pattern[i].val();
                if (letters)
                    os << static_cast<char>('A' + item - 1);
                else
                    os << item;
            } else {
                os << pattern[i];
            }
        }
    }

    /**
     * \file
     * \brief %Example: constrained frequent subsequences of unknown length
     *
     * A pattern must occur in at least -support percent of the input sequences.
     * Matching preserves order and may skip items; repeated items match distinct
     * positions. Each supporting record counts once, including duplicate records.
     * By default the inputs ABCBC, BABC, ABDC must all support the pattern, which
     * must start with A and end with C. AC and ABC are feasible; ABC is longest.
     *
     * Ordinary length and regular constraints restrict the pattern, not the
     * matching positions in the input records. By default, DFS enumerates every
     * qualifying pattern; -search bab finds a longest one.
     *
     * An open list constructs pattern positions as needed, without an end
     * marker or unused suffix variables. Pattern languages therefore describe
     * just the pattern, without padding transitions. The private frequency
     * constraint, a custom propagator, maintains supporting suffixes after the
     * assigned prefix and removes items with insufficient support. The method
     * follows Amina Kemmar, Samir Loudni, Yahia Lebbah, Patrice Boizumault, and
     * Thierry Charnois, "PREFIX-PROJECTION Global Constraint for Sequential
     * Pattern Mining", CP 2015, pp. 226-243,
     * https://doi.org/10.1007/978-3-319-23219-5_17.
     * The supporting suffix lengths also bound how many items can follow the
     * assigned prefix. Projection can be combined with the pattern's length,
     * item, and language restrictions. The open-route example is the simpler
     * introduction to open lists.
     *
     * The paper's Table 1 can be mined with:
     * -sequences ABCBC,BABC,AB,BCD -support 50 -language none.
     * -min-length and -required constrain length and item membership. -language
     * also accepts motif (A, any items, C), re10, re14, re2 (expressions
     * from the paper). Their letters mean item IDs A=1 through Z=26; integer data
     * must use the corresponding mapping for these named expressions.
     *
     * -file reads one sequence per line in -format letters, integers, or spmf.
     * Integer IDs are positive and preserved in output. SPMF records must have
     * singleton itemsets: "1 -1 2 -1 3 -1 -2" is the sequence ABC. Multi-item
     * itemsets are rejected because they define a different mining problem.
     * No gap or time restrictions are supported.
     *
     * \ingroup Example
     */
    Model
    common_pattern_model(const CommonPatternOptions& opt) {
        const PatternMining::Database& database = opt.database();
        const int support = opt.support();
        Model model;
        const OpenIntRefList pattern = model.open_int_list(database.domain(), database.max_length());
        rel(model, pattern.length(), IRT_GQ, opt.min_length());
        const IntRef frequency = model.int_var(support, database.ends.size());
        post(model, "common-pattern projection", {frequency},
             ModelPropagatorCallback([pattern, frequency, database, support](ModelPropagatorContext& context) {
                 PatternMining::OpenProjection::post(context.home(), OpenViewList<Int::IntView>(context.var(pattern)),
                                                     database, support, context.var(frequency));
             }));
        if (opt.language() != PatternMining::Language::NONE)
            extensional(model, pattern, PatternMining::language(opt.language(), database));
        if (!opt.required().empty()) {
            REG alphabet(IntArgs(database.alphabet));
            for (int item : opt.required())
                extensional(model, pattern, *alphabet + REG(item) + *alphabet);
        }
        branch(model, pattern, INT_VAR_NONE(), INT_VAL_MIN());
        if (opt.search() == SEARCH_BAB)
            maximize(model, pattern.length());

        const bool letters = opt.letters();
        const int records = database.ends.size();
        output_callback(model, "common-pattern", {pattern.length(), frequency},
                        [pattern, frequency, letters, records](ModelOutputContext& context) {
                            std::ostream& os = context.stream();
                            const OpenIntVarList items = context.var(pattern);
                            os << "\t";
                            print_items(os, items, letters);
                            os << " (length " << items.length() << ", support " << context.var(frequency) << '/'
                               << records << ")" << '\n';
                        });
        return model;
    }

} // namespace

int
main(int argc, char* argv[]) {
    CommonPatternOptions opt("CommonPattern");
    opt.solutions(0);
    opt.search(SEARCH_DFS);
    opt.search(SEARCH_BAB, "bab", "find a longest pattern");
    opt.search(SEARCH_DFS, "dfs", "enumerate frequent patterns");
    opt.parse_strict(argc, argv);
    try {
        opt.read();
    } catch (const std::invalid_argument& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    run_model(opt, common_pattern_model(opt));
    return 0;
}

// STATISTICS: example-any
