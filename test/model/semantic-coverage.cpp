/*
 *  Main authors:
 *     The Gecode team
 *
 *  Copyright:
 *     The Gecode team, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment.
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
 */
#include "test/model/semantic.hh"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#ifndef GECODE_TEST_MODEL_HEADER_DIR
#error "GECODE_TEST_MODEL_HEADER_DIR must name the gecode/model source directory"
#endif

/**
 * \brief The coverage list of the Model posting functions
 *
 * Model::Semantic::Coverage scans the posting headers in
 * gecode/model/\*.hh for posting functions: declarations that start with
 * GECODE_MODEL_EXPORT or inline and whose first parameter is Model&. Each
 * one must be registered with the semantic harness or listed in the table
 * below. A table entry either excludes a function, with the reason, or
 * records as unresolved the configurations of one signature whose
 * registrations are disabled because the Model posting fails. A signature
 * with unresolved configurations may still be registered for the others.
 * Run with -log to print the counts and the unresolved entries.
 */
namespace Test::Model::Semantic { namespace {

    /// How a table entry accounts for a posting function
    enum class CoverageStatus {
        Excluded,  ///< Deliberately not registered
        Unresolved ///< Failing configurations whose registrations are disabled
    };

    /**
     * A table entry: an empty \a signature covers every overload of
     * \a function in \a header. An unresolved entry names one signature.
     */
    struct CoverageEntry {
        const char* header;
        const char* function;
        const char* signature;
        CoverageStatus status;
        const char* reason;
    };

    constexpr const char* not_a_constraint = "declares search, an objective or output, not a constraint";
    constexpr const char* tracing = "declares tracing, not a constraint";
    constexpr const char* user_callback = "posts user code, which has no native reference";
    constexpr const char* creates_auxiliary = "returns an auxiliary for an expression; the rel registrations post "
                                              "compositions";
    constexpr const char* symmetry_breaking = "symmetry breaking, which removes solutions by design and has no "
                                              "native posting";

    constexpr CoverageStatus excluded = CoverageStatus::Excluded;
    constexpr CoverageStatus unresolved = CoverageStatus::Unresolved;

    /// The posting functions that are excluded or have failing configurations
    const CoverageEntry coverage_table[] = {
        {"runtime.hh", "action", "", excluded, not_a_constraint},
        {"runtime.hh", "afc", "", excluded, not_a_constraint},
        {"runtime.hh", "assign", "", excluded, not_a_constraint},
        {"runtime.hh", "branch", "", excluded, not_a_constraint},
        {"runtime.hh", "chb", "", excluded, not_a_constraint},
        {"runtime.hh", "maximize", "", excluded, not_a_constraint},
        {"runtime.hh", "minimize", "", excluded, not_a_constraint},
        {"runtime.hh", "output", "", excluded, not_a_constraint},
        {"runtime.hh", "output_callback", "", excluded, not_a_constraint},
        {"runtime.hh", "output_text", "", excluded, not_a_constraint},
        {"runtime.hh", "restart_relax", "", excluded, not_a_constraint},
        {"runtime.hh", "trace", "", excluded, tracing},
        {"runtime.hh", "variable_group", "", excluded, not_a_constraint},
        {"runtime.hh", "custom_objective", "", excluded, user_callback},
        {"runtime.hh", "post", "", excluded, user_callback},

        {"int.hh", "expr", "", excluded, creates_auxiliary},

        {"flatzinc.hh", "var_perm_sym", "", excluded, symmetry_breaking},
        {"flatzinc.hh", "var_sqr_sym", "", excluded, symmetry_breaking},
        {"flatzinc.hh", "flatzinc_auxiliary_completion", "", excluded, not_a_constraint},
        {"flatzinc.hh", "seed_flatzinc_random", "", excluded, not_a_constraint},
#if defined(GECODE_HAS_SET_VARS) || defined(GECODE_HAS_FLOAT_VARS)
        {"flatzinc.hh", "flatzinc_completion_branch", "", excluded, not_a_constraint},
#endif
#ifdef GECODE_HAS_SET_VARS
        {"set.hh", "expr", "", excluded, creates_auxiliary},
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        {"float.hh", "expr", "", excluded, creates_auxiliary},
#endif
    };

    /// A posting function declared in an installed header
    struct Declaration {
        std::string header;
        std::string function;
        /**
         * The coverage key: the name and the normalized parameter types. A
         * template puts its normalized template header and return type in
         * front, so that it never shares a key with another overload.
         */
        std::string signature;
    };

    bool
    operator<(const Declaration& a, const Declaration& b) {
        if (a.header != b.header)
            return a.header < b.header;
        return a.signature < b.signature;
    }

    bool
    operator==(const Declaration& a, const Declaration& b) {
        return a.header == b.header && a.signature == b.signature;
    }

    bool
    is_identifier_char(char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    }

    bool
    is_space(char c) {
        return std::isspace(static_cast<unsigned char>(c)) != 0;
    }

    std::string
    trim(const std::string& s) {
        std::size_t first = 0, last = s.size();
        while (first < last && is_space(s[first]))
            first++;
        while (last > first && is_space(s[last - 1]))
            last--;
        return s.substr(first, last - first);
    }

    std::string
    strip_comments(const std::string& text) {
        std::string stripped;
        std::size_t i = 0;
        while (i < text.size()) {
            if (text.compare(i, 2, "/*") == 0) {
                const std::size_t end = text.find("*/", i + 2);
                i = end == std::string::npos ? text.size() : end + 2;
                stripped += ' ';
            } else if (text.compare(i, 2, "//") == 0) {
                i = text.find('\n', i);
                if (i == std::string::npos)
                    i = text.size();
            } else {
                stripped += text[i++];
            }
        }
        return stripped;
    }

    /// Whether a feature macro is defined in this build
    enum class Macro {
        Defined,   ///< A feature macro this build defines
        Undefined, ///< A feature macro this build leaves undefined
        Unknown    ///< Not a feature macro the scanner evaluates
    };

    /// Return whether \a macro is defined in this build
    Macro
    feature_macro(const std::string& macro) {
        if (macro == "GECODE_HAS_SET_VARS") {
#ifdef GECODE_HAS_SET_VARS
            return Macro::Defined;
#else
            return Macro::Undefined;
#endif
        }
        if (macro == "GECODE_HAS_FLOAT_VARS") {
#ifdef GECODE_HAS_FLOAT_VARS
            return Macro::Defined;
#else
            return Macro::Undefined;
#endif
        }
        if (macro == "GECODE_HAS_MPFR") {
#ifdef GECODE_HAS_MPFR
            return Macro::Defined;
#else
            return Macro::Undefined;
#endif
        }
        return Macro::Unknown;
    }

    /// Which lines of one open conditional the scanner keeps
    enum class Branch {
        Compiled, ///< The branch a feature macro selects
        Skipped,  ///< The branch a feature macro rules out
        Both      ///< Both branches of a conditional the scanner cannot evaluate
    };

    /// Return the branch that \a keyword, ifdef or ifndef, on \a macro opens
    Branch
    opened_branch(const std::string& keyword, const std::string& macro) {
        const Macro state = feature_macro(macro);
        if (state == Macro::Unknown)
            return Branch::Both;
        return (state == Macro::Defined) == (keyword == "ifdef") ? Branch::Compiled : Branch::Skipped;
    }

    /// Return the branch that follows \a branch after its else directive
    Branch
    else_branch(Branch branch) {
        switch (branch) {
        case Branch::Compiled:
            return Branch::Skipped;
        case Branch::Skipped:
            return Branch::Compiled;
        case Branch::Both:
            return Branch::Both;
        }
        return Branch::Both;
    }

    /**
     * Return the lines that this build compiles, with every directive
     * removed. Conditionals on the macros of feature_macro() are
     * evaluated; other conditionals keep both branches.
     */
    std::string
    active_text(const std::string& text) {
        std::istringstream lines(text);
        std::string line, active;
        std::vector<Branch> open;
        while (std::getline(lines, line)) {
            const std::string directive = trim(line);
            if (directive.empty() || directive[0] != '#') {
                const bool compiled =
                    std::ranges::all_of(open, [](Branch branch) { return branch != Branch::Skipped; });
                active += (compiled ? line : std::string()) + '\n';
                continue;
            }
            std::string continued = directive;
            while (!continued.empty() && continued.back() == '\\' && std::getline(lines, line))
                continued = continued.substr(0, continued.size() - 1) + trim(line);
            std::istringstream words(continued.substr(1));
            std::string keyword, macro;
            words >> keyword >> macro;
            if (keyword == "ifdef" || keyword == "ifndef")
                open.push_back(opened_branch(keyword, macro));
            else if (keyword == "if")
                open.push_back(Branch::Both);
            else if (keyword == "else" && !open.empty())
                open.back() = else_branch(open.back());
            else if (keyword == "endif" && !open.empty())
                open.pop_back();
            active += '\n';
        }
        return active;
    }

    /// Split a parameter list at top-level commas
    std::vector<std::string>
    split_parameters(const std::string& list) {
        std::vector<std::string> parameters;
        std::string current;
        int depth = 0;
        for (char c : list) {
            if (c == '<' || c == '(')
                depth++;
            else if (c == '>' || c == ')')
                depth--;
            if (c == ',' && depth == 0) {
                parameters.push_back(current);
                current.clear();
            } else {
                current += c;
            }
        }
        if (!trim(current).empty())
            parameters.push_back(current);
        return parameters;
    }

    bool
    is_builtin_type(const std::string& word) {
        static const char* const builtins[] = {"int",   "unsigned", "bool",  "char",   "long",
                                               "short", "double",   "float", "signed", "void"};
        return std::ranges::find(builtins, word) != std::end(builtins);
    }

    /// Return \a parameter without its default argument and its name
    std::string
    parameter_type(const std::string& parameter) {
        std::string type;
        int depth = 0;
        for (char c : parameter) {
            if (c == '<' || c == '(')
                depth++;
            else if (c == '>' || c == ')')
                depth--;
            else if (c == '=' && depth == 0)
                break;
            type += c;
        }
        type = trim(type);
        std::size_t name = type.size();
        while (name > 0 && is_identifier_char(type[name - 1]))
            name--;
        if (name == 0 || name == type.size())
            return type;
        const char before = type[name - 1];
        const std::string word = type.substr(name);
        std::string rest = trim(type.substr(0, name));
        const bool separated = is_space(before) || before == '&' || before == '*' || before == '>' || before == '.';
        if (separated && !is_builtin_type(word) && !rest.empty() && rest != "const" &&
            !std::isdigit(static_cast<unsigned char>(word[0])))
            return rest;
        return type;
    }

    /// Return \a type without the Gecode:: qualifier and without spaces around punctuation
    std::string
    normalize_type(const std::string& type) {
        std::string unqualified;
        for (std::size_t i = 0; i < type.size(); i++)
            if (type.compare(i, 8, "Gecode::") == 0)
                i += 7;
            else
                unqualified += type[i];
        std::string normalized;
        const std::string punctuation = "&*<>,():";
        for (std::size_t i = 0; i < unqualified.size(); i++) {
            const char c = unqualified[i];
            if (!is_space(c)) {
                normalized += c;
                continue;
            }
            std::size_t next = i;
            while (next < unqualified.size() && is_space(unqualified[next]))
                next++;
            const bool after_punctuation = !normalized.empty() && punctuation.contains(normalized.back());
            const bool before_punctuation = next == unqualified.size() || punctuation.contains(unqualified[next]);
            if (!normalized.empty() && !after_punctuation && !before_punctuation)
                normalized += ' ';
            i = next - 1;
        }
        return normalized;
    }

    /// Return where the identifier ending at \a end in \a text begins
    std::size_t
    identifier_start(const std::string& text, std::size_t end) {
        while (end > 0 && is_space(text[end - 1]))
            end--;
        while (end > 0 && is_identifier_char(text[end - 1]))
            end--;
        return end;
    }

    /// Return the identifier ending at \a end in \a text, or empty
    std::string
    identifier_before(const std::string& text, std::size_t end) {
        while (end > 0 && is_space(text[end - 1]))
            end--;
        const std::size_t begin = identifier_start(text, end);
        return text.substr(begin, end - begin);
    }

    /// Whether \a word is a specifier that may precede a return type
    bool
    is_specifier(const std::string& word) {
        return word == "GECODE_MODEL_EXPORT" || word == "inline" || word == "static" || word == "constexpr";
    }

    /// Return \a text without its specifier words
    std::string
    without_specifiers(const std::string& text) {
        std::istringstream words(text);
        std::string word, rest;
        while (words >> word)
            if (!is_specifier(word))
                rest += (rest.empty() ? "" : " ") + word;
        return rest;
    }

    /**
     * Return the end of the template parameter list that follows the
     * keyword template at \a at in \a text, or std::string::npos.
     */
    std::size_t
    template_header_end(const std::string& text, std::size_t at) {
        std::size_t i = at + std::string("template").size();
        while (i < text.size() && is_space(text[i]))
            i++;
        if (i >= text.size() || text[i] != '<')
            return std::string::npos;
        for (int depth = 0; i < text.size(); i++)
            if (text[i] == '<')
                depth++;
            else if (text[i] == '>' && --depth == 0)
                return i + 1;
        return std::string::npos;
    }

    /**
     * Whether the specifier at \a at in \a text follows a template header,
     * possibly after other specifiers. The scan from the keyword template
     * covers such a declaration.
     */
    bool
    follows_template_header(const std::string& text, std::size_t at) {
        std::size_t end = at;
        while (true) {
            while (end > 0 && is_space(text[end - 1]))
                end--;
            const std::size_t begin = identifier_start(text, end);
            if (begin == end || !is_specifier(text.substr(begin, end - begin)))
                break;
            end = begin;
        }
        if (end == 0 || text[end - 1] != '>')
            return false;
        std::size_t open = end - 1;
        for (int depth = 0;; open--) {
            if (text[open] == '>')
                depth++;
            else if (text[open] == '<' && --depth == 0)
                break;
            if (open == 0)
                return false;
        }
        return identifier_before(text, open) == "template";
    }

    /**
     * Parse the declaration that starts at \a start, just after
     * GECODE_MODEL_EXPORT, inline, or the template header
     * \a template_header, if it declares a posting function. The header is
     * empty for a declaration that is not a template.
     */
    std::optional<Declaration>
    parse_declaration(const std::string& header, const std::string& text, std::size_t start,
                      const std::string& template_header) {
        std::size_t open = start;
        int depth = 0;
        for (; open < text.size(); open++) {
            const char c = text[open];
            if (c == '<')
                depth++;
            else if (c == '>')
                depth--;
            else if (depth == 0 && (c == '{' || c == ';'))
                return std::nullopt;
            else if (depth == 0 && c == '(')
                break;
        }
        if (open >= text.size())
            return std::nullopt;
        const std::string function = identifier_before(text, open);
        // Operators never post; their angle brackets would confuse the depth
        if (function.empty() || function == "operator" || text.find("operator", start) < open)
            return std::nullopt;
        std::size_t close = open;
        for (int parens = 0; close < text.size(); close++) {
            if (text[close] == '(')
                parens++;
            else if (text[close] == ')' && --parens == 0)
                break;
        }
        std::vector<std::string> types;
        for (const std::string& parameter : split_parameters(text.substr(open + 1, close - open - 1)))
            types.push_back(normalize_type(parameter_type(parameter)));
        if (types.empty() || types.front() != "Model&")
            return std::nullopt;
        std::string signature;
        if (!template_header.empty()) {
            const std::size_t function_start = identifier_start(text, open);
            signature = normalize_type(template_header) + " " +
                        normalize_type(without_specifiers(text.substr(start, function_start - start))) + " ";
        }
        signature += function + "(";
        for (std::size_t i = 0; i < types.size(); i++)
            signature += (i == 0 ? "" : ",") + types[i];
        return Declaration{header, function, signature + ")"};
    }

    bool
    is_word_at(const std::string& text, std::size_t at, const std::string& word) {
        const std::size_t end = at + word.size();
        return text.compare(at, word.size(), word) == 0 && (at == 0 || !is_identifier_char(text[at - 1])) &&
               (end >= text.size() || !is_identifier_char(text[end]));
    }

    std::vector<Declaration>
    scan_header(const std::string& header, const std::string& source) {
        const std::string text = active_text(strip_comments(source));
        std::vector<Declaration> declarations;
        for (std::size_t i = 0; i < text.size(); i++) {
            std::optional<Declaration> declaration;
            if (is_word_at(text, i, "template")) {
                const std::size_t end = template_header_end(text, i);
                if (end != std::string::npos)
                    declaration = parse_declaration(header, text, end, text.substr(i, end - i));
            }
            for (const char* keyword : {"GECODE_MODEL_EXPORT", "inline"})
                if (is_word_at(text, i, keyword) && !follows_template_header(text, i))
                    declaration = parse_declaration(header, text, i + std::string(keyword).size(), "");
            if (declaration)
                declarations.push_back(*declaration);
        }
        return declarations;
    }

    /// Return the posting functions of every header in \a directory, each once
    std::vector<Declaration>
    scan_headers(const std::string& directory) {
        std::vector<Declaration> declarations;
        std::error_code error;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(directory, error)) {
            if (entry.path().extension() != ".hh")
                continue;
            std::ifstream file(entry.path());
            std::ostringstream source;
            source << file.rdbuf();
            for (Declaration& declaration : scan_header(entry.path().filename().string(), source.str()))
                declarations.push_back(std::move(declaration));
        }
        std::ranges::sort(declarations, std::less<>{});
        declarations.erase(std::ranges::unique(declarations).begin(), declarations.end());
        return declarations;
    }

    /// Return the signatures of every semantic registration
    std::set<std::string>
    registered_signatures() {
        std::set<std::string> signatures;
        for (const ::Test::Base* test = ::Test::Base::tests(); test != nullptr; test = test->next())
            if (const Semantic::Test* registration = dynamic_cast<const Semantic::Test*>(test))
                signatures.insert(registration->signature());
        return signatures;
    }

    bool
    covers(const CoverageEntry& entry, const Declaration& declaration) {
        return entry.header == declaration.header && entry.function == declaration.function &&
               (*entry.signature == '\0' || entry.signature == declaration.signature);
    }

    std::string
    describe(const CoverageEntry& entry) {
        return std::string(entry.header) + " " +
               (*entry.signature == '\0' ? std::string(entry.function) + "(...)" : std::string(entry.signature));
    }

    /// Checks the scanned declarations against registrations and the table
    class Coverage : public ::Test::Base {
    public:
        Coverage() : ::Test::Base("Model::Semantic::Coverage") {}

        bool
        run() override {
            const std::vector<Declaration> declarations = scan_headers(GECODE_TEST_MODEL_HEADER_DIR);
            if (declarations.empty())
                return fail("no posting functions found in " GECODE_TEST_MODEL_HEADER_DIR);
            const std::set<std::string> registered = registered_signatures();
            bool ok = declarations_are_covered(declarations, registered);
            ok = registrations_are_declared(declarations, registered) && ok;
            ok = entries_are_valid(declarations, registered) && ok;
            if (opt.log)
                std::cout << summary(declarations, registered);
            return ok;
        }

    private:
        bool
        fail(const std::string& problem) const {
            // The log is shared; -log runs single-threaded, so only then write it
            if (opt.log)
                olog << name() << ": " << problem << '\n';
            return false;
        }

        /**
         * Whether every declaration is registered or listed, listed at most
         * once, and not both registered and excluded
         */
        bool
        declarations_are_covered(const std::vector<Declaration>& declarations,
                                 const std::set<std::string>& registered) const {
            bool ok = true;
            for (const Declaration& declaration : declarations) {
                const bool is_registered = registered.contains(declaration.signature);
                const CoverageEntry* listing = nullptr;
                std::size_t listings = 0;
                for (const CoverageEntry& entry : coverage_table)
                    if (covers(entry, declaration)) {
                        listing = &entry;
                        listings++;
                    }
                const std::string key = declaration.header + " " + declaration.signature;
                if (listings > 1)
                    ok = fail(key + " is listed more than once");
                else if (is_registered && (listing != nullptr) && (listing->status == CoverageStatus::Excluded))
                    ok = fail(key + " is both registered and excluded");
                else if (!is_registered && (listing == nullptr))
                    ok = fail(key + " is neither registered nor listed");
            }
            return ok;
        }

        /// Whether every registration names a scanned declaration
        bool
        registrations_are_declared(const std::vector<Declaration>& declarations,
                                   const std::set<std::string>& registered) const {
            bool ok = true;
            for (const std::string& signature : registered)
                if (std::ranges::none_of(declarations, [&signature](const Declaration& declaration) {
                        return declaration.signature == signature;
                    }))
                    ok = fail("registration key " + signature + " matches no posting function");
            return ok;
        }

        /**
         * Whether every entry has a reason, matches a declaration, names a
         * signature when unresolved, and, when it covers a whole name, covers
         * no registered overload.
         */
        bool
        entries_are_valid(const std::vector<Declaration>& declarations, const std::set<std::string>& registered) const {
            bool ok = true;
            for (const CoverageEntry& entry : coverage_table) {
                if (*entry.reason == '\0')
                    ok = fail(describe(entry) + " has no reason");
                if ((entry.status == CoverageStatus::Unresolved) && (*entry.signature == '\0'))
                    ok = fail(describe(entry) + " is unresolved but names no signature");
                bool matched = false;
                for (const Declaration& declaration : declarations)
                    if (covers(entry, declaration)) {
                        matched = true;
                        if (*entry.signature == '\0' && registered.contains(declaration.signature))
                            ok = fail(describe(entry) + " covers the registered " + declaration.signature);
                    }
                if (!matched)
                    ok = fail(describe(entry) + " matches no posting function");
            }
            return ok;
        }

        /// Return the counts and the unresolved entries
        std::string
        summary(const std::vector<Declaration>& declarations, const std::set<std::string>& registered) const {
            std::size_t registered_count = 0, excluded_count = 0;
            std::vector<const CoverageEntry*> unresolved;
            for (const Declaration& declaration : declarations)
                if (registered.contains(declaration.signature))
                    registered_count++;
            for (const CoverageEntry& entry : coverage_table) {
                const std::size_t covered = static_cast<std::size_t>(
                    std::count_if(declarations.begin(), declarations.end(),
                                  [&entry](const Declaration& declaration) { return covers(entry, declaration); }));
                if (entry.status == CoverageStatus::Excluded)
                    excluded_count += covered;
                else
                    unresolved.push_back(&entry);
            }
            std::ostringstream s;
            s << "\n  posting functions: " << declarations.size() << "\n  registered: " << registered_count
              << "\n  excluded: " << excluded_count << "\n  unresolved: " << unresolved.size() << '\n';
            for (const CoverageEntry* entry : unresolved)
                s << "    " << describe(*entry) << ": " << entry->reason << '\n';
            return s.str();
        }
    };

    Coverage coverage;

}} // namespace Test::Model::Semantic

// STATISTICS: test-model
