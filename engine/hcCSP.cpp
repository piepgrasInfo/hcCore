#include "engine/hcCSP.h"
#include "engine/hcTools.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <utility>

using std::to_string;

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcCSP_node
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

hcCSP_node::hcCSP_node()
{
    name = "noName_hcCSP_node";
}

void hcCSP_node::dump() const{

    printf("Dumping hcCSP_node %s\n", name.c_str());
}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcCSP_variableNode
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

hcCSP_variableNode::hcCSP_variableNode()
{
    name = "noName_hcCSP_variableNode";
}

hcCSP_variableNode::hcCSP_variableNode(uint domainSize) :
    hcCSP_variableNode()
{
    if(domainSize==0)
    {
        PRINTERR("a variable needs a domain of at least one value");
        return;
    }

    initialDomain       = domainSize;
    numValuesInDomain   = domainSize;
}

bool hcCSP_variableNode::enforceIncomingArcConsistency(){

    for(uint i=0;i<=lastOccSlot;++i)
    {
        if(occupied[i])
        {
            hcCSP_constraintNode &constraint = *(static_cast<hcCSP_constraintNode*>(elements[i]));
            if(!constraint.enforceArcConsistencyTo(this))
                return false;
        }
    }

    domainChanged = false;
    return true;
}

bool hcCSP_variableNode::isAssignmentAllowed(uint value){

    const uint tempValue      = *assignedValue;
    const bool tempAssigned   = *assigned;

    *assignedValue      = value;
    *assigned           = true;

    bool result         = true;

    for(uint i=0;i<=lastOccSlot;++i)
        if(occupied[i])
        {            
            const hcCSP_constraintNode &constraint = *(static_cast<hcCSP_constraintNode*>(elements[i]));
            if(!constraint.consistencyCheck())
            {
                result = false;
                break;
            }
        }

    *assignedValue       = tempValue;
    *assigned            = tempAssigned;

    return result;
}

bool hcCSP_variableNode::assign(uint value){

    if(value >= initialDomain || !valuesAvailable[value])
    {
        PRINTERR("value " + to_string(value) + " is not in the domain of " + name);
        return false;
    }

    *assigned        = true;
    *assignedValue   = value;

    return true;
}

void hcCSP_variableNode::unassign(){

    *this->assigned = false;
}

uint hcCSP_variableNode::getLeastConstrainingValue(){

    const uint tempValue      = *assignedValue;
    const bool tempAssigned   = *assigned;

    uint best         = hcCSP_unassigned;
    std::uint64_t mostLeft = 0;

    for(uint j=0;j<initialDomain;++j)
    {
        if(!valuesAvailable[j] || !isAssignmentAllowed(j))
            continue;

        *assignedValue  = j;
        *assigned       = true;

        // the values every neighbouring constraint still allows its other unassigned variables
        std::uint64_t left = 0;
        for(uint i=0;i<=lastOccSlot;++i)
        {
            if(!occupied[i])
                continue;
            const hcCSP_constraintNode &constraint = *(static_cast<hcCSP_constraintNode*>(elements[i]));
            for(uint q=0;q<constraint.arity;++q)
            {
                const hcCSP_variableNode &other = *constraint.variables[q];
                if(&other == this || *other.assigned)
                    continue;
                for(uint y=0;y<other.initialDomain;++y)
                    if(other.valuesAvailable[y] && constraint.allowsValue(q, y))
                        ++left;
            }
        }

        *assignedValue  = tempValue;
        *assigned       = tempAssigned;

        if(best == hcCSP_unassigned || left > mostLeft)
        {
            best        = j;
            mostLeft    = left;
        }
    }

    return best;
}

void hcCSP_variableNode::dump() const{

    printf("Dumping hcCSP_variableNode %s\n", name.c_str());
    printf("Number of neighboring constraint nodes: %u\n", numOccupiedSlots);
    printf("InitialDomain: %u, domainChanged: %u\n", initialDomain, domainChanged);
}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcCSP_allowedCombination
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

hcCSP_allowedCombination::hcCSP_allowedCombination(std::span<const uint> combination) :
    values(combination.begin(), combination.end())
{}

uint hcCSP_allowedCombination::arity() const{

    return static_cast<uint>(values.size());
}

void hcCSP_allowedCombination::dump() const{

    printf("Dumping allowed combination of arity %u:\n", arity());
    for(uint i=0;i<arity();++i)
        printf("i: %u, value: %u\n", i, values[i]);
}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcCSP_constraintNode
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

hcCSP_constraintNode::hcCSP_constraintNode(uint numVariables) :
    arity(numVariables),
    variables(numVariables, nullptr)
{
    name = "noName_hcCSP_constraintNode";
}

void hcCSP_constraintNode::initialize(){

    if(numNeighbors() != arity)
    {
        PRINTERR("constraint " + name + " has arity " + to_string(arity) + " but " + to_string(numNeighbors()) + " neighbours");
        initialized = false;
        return;             // with more neighbours than the arity, the loop below would write past `variables`
    }

    uint counter = 0;
    for(uint i=0;i <= hcSet<hcGraphNode_NdirNweight>::lastOccSlot;++i)
        if(hcSet<hcGraphNode_NdirNweight>::occupied[i])
        {
            hcGraphNode_NdirNweight *node = hcSet<hcGraphNode_NdirNweight>::elements[i];
            variables[counter++] = (static_cast<hcCSP_variableNode*>(node));
        }

    initialized = true;
}

void hcCSP_constraintNode::setNeighbor(hcGraphNode_NdirNweight & /*other*/, bool /*setOtherNeighbor*/){

    PRINTERR("a constraint's neighbours must be variables: use setNeighbor(hcCSP_variableNode &) — refused");
}

void hcCSP_constraintNode::setNeighbor(hcCSP_variableNode &other, bool setOtherNeighbor){

    hcGraphNode_NdirNweight::setNeighbor(other, setOtherNeighbor);
}

bool hcCSP_constraintNode::binConsistencyCheck(uint a, uint b) const{

    if(arity != 2)
    {
        PRINTERR("constraint " + name + " has arity " + to_string(arity) + "; a binary check needs 2");
        return false;
    }

    for(uint i=0;i<=relation.lastOccSlot;++i)
    {
        if(relation.occupied[i])
        {
            hcCSP_allowedCombination &comb = *relation.elements[i];
            if(comb.values[0] == a && comb.values[1] == b)
                return true;
        }
    }

    return false;
}

bool hcCSP_constraintNode::consistencyCheck(std::span<const uint> values) const{

    for(uint i=0;i<=relation.lastOccSlot;++i)
    {
        if(relation.occupied[i])
        {
            hcCSP_allowedCombination &combo = relation[i];

            bool breaker = false;
            for(uint j=0;j<arity;++j)
            {
                if(values[j] != combo.values[j])
                {
                    breaker = true;
                    break;
                }
            }

            if(!breaker)
                return true;
        }
    }

    return false;
}

bool hcCSP_constraintNode::consistencyCheck() const{

    return allows(currentValues());
}

bool hcCSP_constraintNode::allows(std::span<const uint> values) const{

    for(uint i=0;i<=relation.lastOccSlot;++i)
    {
        if(relation.occupied[i])
        {
            hcCSP_allowedCombination &combo = relation[i];

            bool breaker = false;
            for(uint j=0;j<arity;++j)
            {
                if(values[j] != hcCSP_unassigned && values[j] != combo.values[j])
                {
                    breaker = true;
                    break;
                }
            }
            if(!breaker)
                return true;
        }
    }

    return false;
}

bool hcCSP_constraintNode::allowsValue(uint position, uint value) const{

    std::vector<uint> values = currentValues();
    values[position] = value;
    return allows(values);
}

bool hcCSP_constraintNode::forwardCheck(uint position, uint /*value*/, hcCSP_propagator &propagator) const{

    for(uint q=0;q<arity;++q)
    {
        if(q == position || propagator.isAssigned(q))
            continue;
        for(uint y=0;y<variables[q]->initialDomain;++y)
            if(propagator.isAvailable(q, y) && !allowsValue(q, y) && !propagator.remove(q, y))
                return false;
    }
    return true;
}

void hcCSP_constraintNode::assigned(uint /*position*/, uint /*value*/){}

void hcCSP_constraintNode::unassigned(uint /*position*/, uint /*value*/){}

uint hcCSP_constraintNode::positionOf(const hcCSP_variableNode *variable) const{

    for(uint j=0;j<arity;++j)
        if(variables[j] == variable)
            return j;
    return hcCSP_unassigned;
}

std::vector<uint> hcCSP_constraintNode::currentValues() const{

    std::vector<uint> values(arity, hcCSP_unassigned);
    for(uint j=0;j<arity;++j)
    {
        const hcCSP_variableNode &var = *variables[j];
        if(*var.assigned)
            values[j] = *var.assignedValue;
    }
    return values;
}

bool hcCSP_constraintNode::supported(std::vector<uint> &values, uint position) const{

    if(!allows(values))
        return false;
    if(position == arity)
        return true;
    if(values[position] != hcCSP_unassigned)
        return supported(values, position + 1);

    const hcCSP_variableNode &var = *variables[position];
    for(uint y=0;y<var.initialDomain;++y)
    {
        if(!var.valuesAvailable[y])
            continue;
        values[position] = y;
        if(supported(values, position + 1))
        {
            values[position] = hcCSP_unassigned;
            return true;
        }
    }
    values[position] = hcCSP_unassigned;
    return false;
}

bool hcCSP_constraintNode::enforceGeneralizedArcConsistency(){

    std::vector<uint> values = currentValues();
    for(uint j=0;j<arity;++j)
    {
        hcCSP_variableNode &var = *variables[j];
        if(*var.assigned)
            continue;
        for(uint y=0;y<var.initialDomain;++y)
        {
            if(!var.valuesAvailable[y])
                continue;
            values[j] = y;
            const bool ok = supported(values, 0);
            values[j] = hcCSP_unassigned;
            if(ok)
                continue;
            var.valuesAvailable[y] = false;
            var.domainChanged = true;
            if(var.numValuesInDomain > 0)
                --var.numValuesInDomain;
            bool any = false;
            for(uint z=0;z<var.initialDomain && !any;++z)
                any = var.valuesAvailable[z];
            if(!any)
            {
                PRINTMSG(3, "no value left for variable " + var.name);
                return false;
            }
        }
    }
    return true;
}

bool hcCSP_constraintNode::enforceArcConsistencyFrom(hcCSP_variableNode *fromNode){

    if(arity != 2)
    {
        PRINTERR("constraint " + name + " has arity " + to_string(arity) + "; arc consistency needs 2");
        return false;
    }

    hcCSP_variableNode* node0 = (static_cast<hcCSP_variableNode*>(hcSet<hcGraphNode_NdirNweight>::elements[0]));
    hcCSP_variableNode* node1 = (static_cast<hcCSP_variableNode*>(hcSet<hcGraphNode_NdirNweight>::elements[1]));

    hcCSP_variableNode* toNode = nullptr;
    bool revDirection = false;

    if(node0 == fromNode)
    {
        toNode          = node1;
        revDirection    = false;
    }
    else if(node1 == fromNode)
    {
        toNode          = node0;
        revDirection    = true;
    }
    else
    {
        PRINTERR("variable " + fromNode->name + " is not a neighbour of constraint " + name);
        return false;
    }

    for(uint i=0;i<fromNode->initialDomain;++i)
    {
        if(fromNode->valuesAvailable[i])
        {
            bool breaker = false;
            for(uint j=0;j<toNode->initialDomain;++j)
            {
                if(toNode->valuesAvailable[j])
                {
                    bool consistent;
                    if(!revDirection)
                    {
                        consistent = binConsistencyCheck(i, j);
                    }
                    else
                    {
                        consistent = binConsistencyCheck(j, i);
                    }

                    if(consistent)
                    {
                        breaker = true;
                        break;
                    }
                }
            }

            if(!breaker)    // no valid combination found for fromNode = i -> delete i from domain
            {
                fromNode->valuesAvailable[i]     = false;
                fromNode->domainChanged = true;
                --fromNode->numValuesInDomain;
                if(fromNode->numValuesInDomain == 0)
                {
                    PRINTMSG(3, "no value left for variable " + fromNode->name);
                    return false;
                }
            }
        }
    }

    return true;
}

bool hcCSP_constraintNode::enforceArcConsistencyTo(hcCSP_variableNode *toNode){

    hcCSP_variableNode* node0 = (static_cast<hcCSP_variableNode*>(hcSet<hcGraphNode_NdirNweight>::elements[0]));
    hcCSP_variableNode* node1 = (static_cast<hcCSP_variableNode*>(hcSet<hcGraphNode_NdirNweight>::elements[1]));

    if(node0 == toNode)
        return enforceArcConsistencyFrom(node1);

    if(node1 == toNode)
        return enforceArcConsistencyFrom(node0);

    PRINTERR("variable " + toNode->name + " is not a neighbour of constraint " + name);
    return false;
}

bool hcCSP_constraintNode::enforceArcConsistency(){

    if(arity != 2)
    {
        PRINTERR("constraint " + name + " has arity " + to_string(arity) + "; arc consistency needs 2");
        return false;
    }

    hcCSP_variableNode &var0 = *(static_cast<hcCSP_variableNode*>(hcSet<hcGraphNode_NdirNweight>::elements[0]));
    hcCSP_variableNode &var1 = *(static_cast<hcCSP_variableNode*>(hcSet<hcGraphNode_NdirNweight>::elements[1]));

    if(!enforceArcConsistencyFrom(&var0))
        return false;

    if(var0.domainChanged)
        var0.enforceIncomingArcConsistency();

    if(!enforceArcConsistencyFrom(&var1))
        return false;

    return true;
}

void hcCSP_constraintNode::dump() const{

    printf("Dumping hcCSP_constraintNode %s\n", name.c_str());
    printf("Arity: %u, initialized: %u\n", arity, initialized);

    if(initialized)
    {
        for(uint i=0;i<arity;++i)
        {
            printf("Var%u: %s, domainChanged: %u\n", i, variables[i]->name.c_str(), variables[i]->domainChanged);
        }
    }

    printf("Allowed combinations:\n");
    for(uint i=0;i<=relation.lastOccSlot;++i)
    {
        if(relation.occupied[i])
            relation[i].dump();
    }

    printf("\n");
}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcCSP_graph
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

namespace {

/*!	\brief takes a neighbour out of a node's set, as often as it is there: an hcSet can hold an address twice
 * 	\param	node		the node whose set it is
 * 	\param	neighbour	the node it forgets
 */
void forget(hcGraphNode_NdirNweight &node, hcGraphNode_NdirNweight &neighbour)
{
    while(node.removeElement(neighbour) >= 0)
    {}
}

/*!	\brief whether a constraint holds a variable's address: as a neighbour, or in what initialize() took
 * 	\param	constraint	the constraint
 * 	\param	variable	the variable
 * 	\return true if it does
 */
bool holds(const hcCSP_constraintNode &constraint, const hcCSP_variableNode &variable)
{
    return constraint.hasElement(variable)
        || std::find(constraint.variables.begin(), constraint.variables.end(), &variable) != constraint.variables.end();
}

/*!	\brief a constraint and a variable forget each other, and the constraint is as before its initialize()
 * 	\param	constraint	the constraint: \c initialized false and \c variables null afterwards
 * 	\param	variable	the variable
 */
void detach(hcCSP_constraintNode &constraint, hcCSP_variableNode &variable)
{
    forget(constraint, variable);
    forget(variable, constraint);
    constraint.variables.assign(constraint.arity, nullptr);
    constraint.initialized = false;
}

/*!	\brief takes a variable out of an assignment: its flag, its value and its slice of the domains. The variables
 * 		   behind it move up; those linked to the assignment are linked to their new places
 * 	\param	assignment	the assignment; nothing happens when it does not list the variable
 * 	\param	variable	the variable
 */
void takeOut(hcCSP_assignment &assignment, const hcCSP_variableNode &variable)
{
    for(uint k=0;k<assignment.numVariables;)
    {
        if(assignment.variables[k] != &variable)
        {
            ++k;
            continue;
        }

        const uint n        = assignment.numVariables;
        const uint begin    = assignment.offsets[k];
        const uint end      = k+1 < n ? assignment.offsets[k+1] : assignment.numDomainBools;
        const uint width    = end - begin;

        for(uint i=k+1;i<n;++i)
        {
            hcCSP_variableNode &later = *assignment.variables[i];
            if(later.valuesAvailable == assignment.domains.get() + assignment.offsets[i])
                later.valuesAvailable -= width;
            if(later.assigned == assignment.assigned.get() + i)
                --later.assigned;
            if(later.assignedValue == assignment.assignedValues.data() + i)
                --later.assignedValue;
        }

        std::copy(assignment.domains.get() + end, assignment.domains.get() + assignment.numDomainBools,
                  assignment.domains.get() + begin);
        std::copy(assignment.assigned.get() + k + 1, assignment.assigned.get() + n, assignment.assigned.get() + k);
        assignment.variables.erase(assignment.variables.begin() + k);           // erasing does not reallocate
        assignment.assignedValues.erase(assignment.assignedValues.begin() + k);
        assignment.offsets.erase(assignment.offsets.begin() + k);
        for(uint i=k;i<n-1;++i)
            assignment.offsets[i] -= width;
        assignment.numDomainBools -= width;
        assignment.numVariables = n - 1;
    }
}

}	// namespace

hcCSP_graph::hcCSP_graph()
{
    name = "noName_hcCSP_graph";
}

hcCSP_graph::~hcCSP_graph() = default;		// here, where hcCSP_assignment is complete

void hcCSP_graph::appendConstraint(hcCSP_constraintNode &constraint){

    appendElement(constraint);
    constraints.appendElement(constraint);
}

void hcCSP_graph::removeConstraint(hcCSP_constraintNode &constraint){

    // its variables hold it by address: they forget it before it is deleted
    while(constraint.numNeighbors() > 0)
        constraint.removeNeighbor(constraint[constraint.lastOccSlot]);

    // so does a variable of the problem that was connected from its own side only
    for(uint i=0;i<variables.numMaxSlots && i<=variables.lastOccSlot;++i)
        if(variables.occupied[i])
            forget(variables[i], constraint);

    constraints.removeElement(constraint);
    removeElement(constraint);
}

void hcCSP_graph::appendVariable(hcCSP_variableNode &variable){

    appendElement(variable);
    variables.appendElement(variable);
}

void hcCSP_graph::removeVariable(hcCSP_variableNode &variable){

    // a constraint without one of its variables means nothing, and holds the variable by address: they go first. One
    // that is not this problem's cannot be deleted here: it stays, without any of its variables and as before its
    // initialize()
    while(variable.numNeighbors() > 0)
    {
        hcGraphNode_NdirNweight &neighbour = variable[variable.lastOccSlot];
        if(auto *constraint = dynamic_cast<hcCSP_constraintNode *>(&neighbour))
        {
            detach(*constraint, variable);
            removeConstraint(*constraint);
        }
        else                                // the base's setNeighbor() takes any node: the two forget each other
        {
            forget(neighbour, variable);
            forget(variable, neighbour);
        }
    }

    // so does a constraint of the problem that the variable does not know: connected from the constraint's side
    // only, or disconnected since its initialize()
    for(uint i=0;i<constraints.numMaxSlots && i<=constraints.lastOccSlot;++i)
        if(constraints.occupied[i] && holds(constraints[i], variable))
            removeConstraint(constraints[i]);

    // a variable of the problem that holds it as a neighbour from its own side only forgets it
    for(uint i=0;i<variables.numMaxSlots && i<=variables.lastOccSlot;++i)
        if(variables.occupied[i])
            forget(variables[i], variable);

    // the working assignment lists the variable by address as well: it is taken out
    for(uint i=0;i<assignments.numMaxSlots && i<=assignments.lastOccSlot;++i)
        if(assignments.occupied[i])
            takeOut(assignments[i], variable);

    variables.removeElement(variable);
    removeElement(variable);
}

bool hcCSP_graph::enforceArcConsistency(){

    for(uint i=0;i<=constraints.lastOccSlot;++i)
    {
        if(constraints.occupied[i])
        {            
            PRINTMSG(3, "arc consistency of constraint " + constraints.elements[i]->name);
            if(!constraints.elements[i]->enforceArcConsistency())
                return false;
        }
    }

    // until no domain changes: each variable whose domain shrank has its neighbours revised against it,
    // which can shrink theirs
    bool changed = true;

    while(changed)
    {
        changed = false;
        for(uint i=0;i<=variables.lastOccSlot;++i)
        {
            if(variables.occupied[i] && variables.elements[i]->domainChanged)
                if(!variables.elements[i]->enforceIncomingArcConsistency())
                    return false;
        }

        for(uint i=0;i<=variables.lastOccSlot;++i)
            if(variables.occupied[i] && variables.elements[i]->domainChanged)
            {
                changed = true;
                break;
            }
    }

    return true;
}

void hcCSP_graph::initialize(){

    solution.reset();
    assignments.init(1024);
    auto initialAssignment = std::make_unique<hcCSP_assignment>(variables);
    assignments.appendElement(*initialAssignment.release());		// the hcSetStorage owns it from here

    // the unary constraints narrow their variable's domain once, before any search
    for(uint i=0;i<=constraints.lastOccSlot;++i)
    {
        if(!constraints.occupied[i] || constraints[i].arity != 1 || !constraints[i].initialized)
            continue;
        hcCSP_constraintNode &unary = constraints[i];
        hcCSP_variableNode &var = *unary.variables[0];
        for(uint y=0;y<var.initialDomain;++y)
        {
            const uint value[1] = {y};
            if(var.valuesAvailable[y] && !unary.allows(value))
                var.valuesAvailable[y] = false;
        }
    }
    initialized = true;
}

bool hcCSP_graph::solve(){

    return solve(hcCSP_searchOptions{}).found;
}

namespace {

/*!	\brief one search over a graph's working assignment: the trail, the domain sizes, the limits	*/
class searcher{
public:

    searcher(hcCSP_graph &graph, const hcCSP_searchOptions &options);

    /*!	\brief the search; the result is filled in	*/
    void run();

    hcCSP_searchResult result;      /*!< \brief how it went	*/

private:

    /*!	\brief the constraint's variables by position, as the search's indices	*/
    class propagator final : public hcCSP_propagator{
    public:

        propagator(searcher &search, const std::vector<uint> &indices) : search(&search), indices(&indices) {}

        [[nodiscard]] bool isAssigned(uint position) const override { return search->work->assigned[(*indices)[position]]; }
        [[nodiscard]] uint value(uint position) const override { return search->work->assignedValues[(*indices)[position]]; }
        [[nodiscard]] bool isAvailable(uint position, uint value) const override
        {
            return search->isAvailable((*indices)[position], value);
        }
        [[nodiscard]] uint domainSize(uint position) const override { return search->sizes[(*indices)[position]]; }
        bool remove(uint position, uint value) override { return search->remove((*indices)[position], value); }

    private:

        searcher *search;                       /*!< \brief not owned	*/
        const std::vector<uint> *indices;       /*!< \brief not owned	*/
    };

    struct trailEntry{
        bool assignment;    /*!< \brief an assignment (else a removed value)	*/
        uint variable;      /*!< \brief the search's index				*/
        uint value;         /*!< \brief the value						*/
    };

    struct incidence{
        uint constraint;    /*!< \brief the constraint's index	*/
        uint position;      /*!< \brief the variable's position in it	*/
    };

    [[nodiscard]] bool isAvailable(uint var, uint value) const { return work->domains[work->offsets[var] + value]; }
    bool remove(uint var, uint value);
    [[nodiscard]] int pick() const;
    [[nodiscard]] bool limited();
    bool descend();
    void assign(uint var, uint value);
    [[nodiscard]] bool propagate(uint var, uint value);
    void undo(std::size_t mark);
    void keep(double cost);

    hcCSP_graph *graph;                                 /*!< \brief not owned						*/
    const hcCSP_searchOptions *options;                 /*!< \brief not owned						*/
    hcCSP_assignment *work = nullptr;                   /*!< \brief the working assignment			*/
    std::vector<hcCSP_constraintNode *> constraints;    /*!< \brief in the constraint set's order	*/
    std::vector<std::vector<uint>> indicesOf;           /*!< \brief per constraint, its variables' indices	*/
    std::vector<std::vector<incidence>> incident;       /*!< \brief per variable, its constraints		*/
    std::vector<uint> sizes;                            /*!< \brief per variable, its domain's size	*/
    std::vector<uint> degree;                           /*!< \brief per variable, its constraints' count	*/
    std::vector<trailEntry> trail;                      /*!< \brief the changes since the start		*/
    double bound;                                       /*!< \brief solutions must cost less			*/
    bool stop = false;                                  /*!< \brief a solution or a limit ended it	*/
};

searcher::searcher(hcCSP_graph &g, const hcCSP_searchOptions &o) :
    graph(&g),
    options(&o),
    bound(o.bound)
{
    work = &graph->assignments[0];
    const uint n = work->numVariables;

    std::map<const hcCSP_variableNode *, uint> index;
    for(uint v=0;v<n;++v)
        index.emplace(work->variables[v], v);

    incident.resize(n);
    for(uint i=0;i<=graph->constraints.lastOccSlot;++i)
    {
        if(!graph->constraints.occupied[i])
            continue;
        hcCSP_constraintNode &c = graph->constraints[i];
        const auto ci = static_cast<uint>(constraints.size());
        constraints.push_back(&c);
        std::vector<uint> indices;
        for(uint j=0;j<c.arity;++j)
        {
            const auto found = index.find(c.variables[j]);
            const uint v = found == index.end() ? hcCSP_unassigned : found->second;
            indices.push_back(v);
            if(v != hcCSP_unassigned)
                incident[v].push_back({.constraint = ci, .position = j});
        }
        indicesOf.push_back(std::move(indices));
    }

    sizes.assign(n, 0);
    degree.assign(n, 0);
    for(uint v=0;v<n;++v)
    {
        for(uint y=0;y<work->variables[v]->initialDomain;++y)
            if(isAvailable(v, y))
                ++sizes[v];
        degree[v] = static_cast<uint>(incident[v].size());
    }
}

bool searcher::remove(uint var, uint value)
{
    if(isAvailable(var, value))
    {
        work->domains[work->offsets[var] + value] = false;
        --sizes[var];
        trail.push_back({.assignment = false, .variable = var, .value = value});
        if(options->onRemove)
            options->onRemove(var, value);
    }
    return sizes[var] > 0;
}

int searcher::pick() const
{
    int best = -1;
    for(uint v=0;v<work->numVariables;++v)
    {
        if(work->assigned[v])
            continue;
        if(options->order == hcCSP_searchOptions::variableOrder::chronological)
            return static_cast<int>(v);
        if(best < 0)
        {
            best = static_cast<int>(v);
            continue;
        }
        const auto b = static_cast<uint>(best);
        if(sizes[v] < sizes[b] || (sizes[v] == sizes[b] && degree[v] > degree[b]))
            best = static_cast<int>(v);
    }
    return best;
}

bool searcher::limited()
{
    if(options->nodeLimit != 0 && result.nodes >= options->nodeLimit)
    {
        result.nodeLimitReached = true;
        return true;
    }
    if(options->deadline && options->checkEvery != 0 && result.nodes % options->checkEvery == 0
       && std::chrono::steady_clock::now() >= *options->deadline)
    {
        result.deadlineReached = true;
        return true;
    }
    return false;
}

void searcher::assign(uint var, uint value)
{
    work->assigned[var] = true;
    work->assignedValues[var] = value;
    trail.push_back({.assignment = true, .variable = var, .value = value});
    if(options->onAssign)
        options->onAssign(var, value);
    for(const incidence &in : incident[var])
        constraints[in.constraint]->assigned(in.position, value);
}

bool searcher::propagate(uint var, uint value)
{
    for(const incidence &in : incident[var])
    {
        propagator view(*this, indicesOf[in.constraint]);
        if(!constraints[in.constraint]->forwardCheck(in.position, value, view))
            return false;
    }
    return true;
}

void searcher::undo(std::size_t mark)
{
    while(trail.size() > mark)
    {
        const trailEntry entry = trail.back();
        trail.pop_back();
        if(entry.assignment)
        {
            const auto &in = incident[entry.variable];
            for(auto it = in.rbegin(); it != in.rend(); ++it)
                constraints[it->constraint]->unassigned(it->position, entry.value);
            if(options->onUnassign)
                options->onUnassign(entry.variable, entry.value);
            work->assigned[entry.variable] = false;
        }
        else
        {
            work->domains[work->offsets[entry.variable] + entry.value] = true;
            ++sizes[entry.variable];
            if(options->onRestore)
                options->onRestore(entry.variable, entry.value);
        }
    }
}

void searcher::keep(double cost)
{
    graph->solution = std::make_unique<hcCSP_assignment>(*work);
    result.found = true;
    result.cost = cost;
    ++result.solutions;
    if(options->onSolution)
        options->onSolution(*graph->solution, cost);
}

bool searcher::descend()
{
    const int picked = pick();
    if(picked < 0)
    {
        PRINTMSG(3, "solution found after " + to_string(result.nodes) + " nodes");
        if(!options->cost)
        {
            keep(0.0);
            return true;            // the first solution ends the search; the variables stay linked to it
        }
        const double c = options->cost();
        if(c < bound)
        {
            bound = c;
            keep(c);
        }
        return false;
    }

    const auto var = static_cast<uint>(picked);
    hcCSP_variableNode &node = *work->variables[var];
    std::vector<uint> values;
    for(uint y=0;y<node.initialDomain;++y)
        if(isAvailable(var, y))
            values.push_back(y);
    if(options->valueOrder)
        options->valueOrder(node, values);

    for(const uint y : values)
    {
        // without forward checking the assigned neighbours are asked now, as v1.1.0 did
        if(!options->forwardChecking && !node.isAssignmentAllowed(y))
            continue;
        if(limited())
        {
            stop = true;
            return true;
        }
        ++result.nodes;
        const std::size_t mark = trail.size();
        assign(var, y);
        PRINTMSG(3, "depth " + to_string(trail.size()) + ": " + node.name + " = " + to_string(y));
        bool open = !options->forwardChecking || propagate(var, y);
        if(open && options->cost && options->lowerBound && !(options->lowerBound() < bound))
            open = false;
        if(open && descend())
            return true;
        undo(mark);
    }
    return false;
}

void searcher::run()
{
    const bool firstSolution = descend() && !stop;
    result.complete = !stop && !firstSolution;
    // the variables stay linked to a first solution; anything else ends with nothing assigned
    if(!firstSolution)
        undo(0);
}

}	// namespace

hcCSP_searchResult hcCSP_graph::solve(const hcCSP_searchOptions &options){

    initialize();

    for(uint i=0;i<=constraints.lastOccSlot;++i)
        if(constraints.occupied[i] && !constraints[i].initialized)
        {
            PRINTERR("constraint " + constraints[i].name
                     + " is not initialised: call its initialize() once its variables are connected");
            return hcCSP_searchResult{};
        }

    searcher search(*this, options);
    search.run();
    return search.result;
}

void hcCSP_graph::dump() const{

    printf("Dumping hcCSP_graph %s\n", name.c_str());

}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcCSP_assignment
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

// the first assignment of a search, made once when it starts
hcCSP_assignment::hcCSP_assignment(const hcSet<hcCSP_variableNode> &nodes) :
    numVariables(nodes.numOccupiedSlots),
    variables(numVariables, nullptr),
    offsets(numVariables, 0),
    assigned(std::make_unique<bool[]>(numVariables)),
    assignedValues(numVariables, 0)
{
    uint counterVar         = 0;

    for(uint i=0;i<=nodes.lastOccSlot;++i)
    {
        if(nodes.occupied[i])
        {
            variables[counterVar]       = &nodes[i];
            if(counterVar != numVariables-1)
            {
                offsets[counterVar+1]   = offsets[counterVar] + nodes[i].initialDomain;
                ++counterVar;
            }
            numDomainBools += nodes[i].initialDomain;
        }
    }

    // every domain full: there are no unary constraints
    domains = std::make_unique<bool[]>(numDomainBools);
    std::fill_n(domains.get(), numDomainBools, true);

    linkNodes();
}

hcCSP_assignment::hcCSP_assignment(const hcCSP_assignment &other) :
    numVariables(other.numVariables),
    variables(other.variables),
    offsets(other.offsets),
    assigned(std::make_unique<bool[]>(other.numVariables)),
    assignedValues(other.assignedValues),
    numDomainBools(other.numDomainBools),
    domains(std::make_unique<bool[]>(other.numDomainBools))
{
    std::copy_n(other.assigned.get(), numVariables, assigned.get());
    std::copy_n(other.domains.get(), numDomainBools, domains.get());
}

hcCSP_assignment::hcCSP_assignment(hcCSP_assignment &&other) noexcept :
    hcCSP_assignment()
{
    swap(other);
}

hcCSP_assignment &hcCSP_assignment::operator=(hcCSP_assignment other) noexcept
{
    swap(other);
    return *this;
}

void hcCSP_assignment::swap(hcCSP_assignment &other) noexcept
{
    std::swap(numVariables, other.numVariables);
    std::swap(variables, other.variables);
    std::swap(offsets, other.offsets);
    std::swap(assigned, other.assigned);
    std::swap(assignedValues, other.assignedValues);
    std::swap(numDomainBools, other.numDomainBools);
    std::swap(domains, other.domains);
}

bool hcCSP_assignment::isComplete() const{

    for(uint i=0;i<numVariables;++i)
        if(!assigned[i])
            return false;
    return true;
}

void hcCSP_assignment::linkNodes(){

    for(uint i=0;i<numVariables;++i)
    {
        variables[i]->valuesAvailable        = domains.get() + offsets[i];
        variables[i]->assigned      = assigned.get() + i;
        variables[i]->assignedValue = assignedValues.data() + i;
    }
}

void hcCSP_assignment::dump() const{

    printf("Dump assignment:\n");
    for(uint i=0;i<numVariables;++i)
    {
        if(assigned[i])
            printf("Node %u (%s) assigned value %u\n", i, variables[i]->name.c_str(), assignedValues[i]);
        else
            printf("Node %u (%s) not assigned\n", i, variables[i]->name.c_str());
    }
}
