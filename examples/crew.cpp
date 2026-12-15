/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2004
 *     Christian Schulte, 2004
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
#include <gecode/model/driver.hh>

#include <vector>

using namespace Gecode;

namespace {
    enum Employee {
        Tom,
        David,
        Jeremy,
        Ron,
        Joe,
        Bill,
        Fred,
        Bob,
        Mario,
        Ed,
        Carol,
        Janet,
        Tracy,
        Marilyn,
        Carolyn,
        Cathy,
        Inez,
        Jean,
        Heather,
        Juliet
    };
    const int no_of_employees = Juliet + 1;

    struct Flight {
        int staff, stewards, hostesses, french, spanish, german;
    };

    const char*
    employee_to_name(Employee e) {
        static const char* names[] = {"Tom",     "David", "Jeremy", "Ron",   "Joe",     "Bill",  "Fred",
                                      "Bob",     "Mario", "Ed",     "Carol", "Janet",   "Tracy", "Marilyn",
                                      "Carolyn", "Cathy", "Inez",   "Jean",  "Heather", "Juliet"};
        return names[static_cast<int>(e)];
    }

    const int stewards[] = {Tom, David, Jeremy, Ron, Joe, Bill, Fred, Bob, Mario, Ed};
    const int hostesses[] = {Carol, Janet, Tracy, Marilyn, Carolyn, Cathy, Inez, Jean, Heather, Juliet};
    const int french_speaking[] = {Bill, Inez, Jean, Juliet};
    const int german_speaking[] = {Tom, Jeremy, Mario, Cathy, Juliet};
    const int spanish_speaking[] = {Joe, Bill, Fred, Mario, Marilyn, Inez, Heather};

    const Flight required_crew[] = {{4, 1, 1, 1, 1, 1}, {5, 1, 1, 1, 1, 1}, {5, 1, 1, 1, 1, 1}, {6, 2, 2, 1, 1, 1},
                                    {7, 3, 3, 1, 1, 1}, {4, 1, 1, 1, 1, 1}, {5, 1, 1, 1, 1, 1}, {6, 1, 1, 1, 1, 1},
                                    {6, 2, 2, 1, 1, 1}, {7, 3, 3, 1, 1, 1}};
    const int no_of_flights = sizeof(required_crew) / sizeof(Flight);

    template <std::size_t N>
    IntSet
    set_of(const int (&values)[N]) {
        return IntSet(values, static_cast<int>(N));
    }
} // namespace

/**
 * \file
 * \brief %Example: Airline crew allocation
 *
 * Assign 20 flight attendants to 10 flights. Each flight needs a certain
 * number of cabin crew, and they have to speak certain languages.
 * Every cabin crew member has two flights off after an attended flight.
 *
 * \ingroup Example
 */
static Model
crew(const ModelOptions&) {
    Model model;
    IntSet universe(0, no_of_employees - 1);
    std::vector<SetRef> flight;
    flight.reserve(no_of_flights);
    const IntSet categories[] = {set_of(stewards), set_of(hostesses), set_of(spanish_speaking), set_of(french_speaking),
                                 set_of(german_speaking)};
    SetAux category[5];
    for (int j = 0; j < 5; j++)
        category[j] = model.set_aux(categories[j], categories[j]);

    for (int i = 0; i < no_of_flights; i++) {
        flight.push_back(model.set_var(IntSet::empty, universe, required_crew[i].staff, required_crew[i].staff));
        const int required[] = {required_crew[i].stewards, required_crew[i].hostesses, required_crew[i].spanish,
                                required_crew[i].french, required_crew[i].german};
        for (int j = 0; j < 5; j++) {
            auto intersection = model.set_aux(IntSet::empty, categories[j], required[j], categories[j].size());
            rel(model, flight[i], SOT_INTERSECTION, category[j], SRT_EQ, intersection);
        }
    }

    for (int i = 0; i < no_of_flights - 2; i++) {
        rel(model, flight[i], SRT_DISJOINT, flight[i + 1]);
        rel(model, flight[i], SRT_DISJOINT, flight[i + 2]);
    }
    rel(model, flight[no_of_flights - 2], SRT_DISJOINT, flight[no_of_flights - 1]);

    branch(model, flight, SET_VAR_NONE(), SET_VAL_MIN_INC());
    ModelDependencies dependencies;
    dependencies.sets = flight;
    output_callback(model, "crew", dependencies, [flight](ModelOutputContext& context) {
        for (int i = 0; i < no_of_flights; i++) {
            context.stream() << "\tFlight " << i + 1 << ":" << '\n'
                             << "\t\tCrew\tStew.\tHost.\tFrench\tSpanish\tGerman" << '\n'
                             << "\t\t" << required_crew[i].staff << "\t" << required_crew[i].stewards << "\t"
                             << required_crew[i].hostesses << "\t" << required_crew[i].spanish << "\t"
                             << required_crew[i].french << "\t" << required_crew[i].german << '\n'
                             << "\t\tSchedule:" << '\n'
                             << "\t\t";
            const SetVar crew = context.var(flight[i]);
            if (!crew.assigned())
                context.stream() << "\tRequired: ";
            for (SetVarGlbValues value(crew); value(); ++value)
                context.stream() << employee_to_name(static_cast<Employee>(value.val())) << " ";
            if (!crew.assigned()) {
                context.stream() << '\n' << "\t\t\tPossible: ";
                for (SetVarUnknownValues value(crew); value(); ++value)
                    context.stream() << employee_to_name(static_cast<Employee>(value.val())) << " ";
            }
            context.stream() << '\n' << '\n';
        }
    });
    return model;
}

int
main(int argc, char* argv[]) {
    ModelOptions opt("Crew");
    opt.iterations(100);
    opt.parse_strict(argc, argv);

    Model model = crew(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
