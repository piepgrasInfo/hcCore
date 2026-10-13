#include "engine/hcCSP.h"
#include "engine/hcTools.h"

#include <algorithm>
#include <cstdio>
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


    for(uint i=0;i<=relation.lastOccSlot;++i)
    {
        if(relation.occupied[i])
        {            
            hcCSP_allowedCombination &combo = relation[i];            

            bool breaker = false;
            for(uint j=0;j<arity;++j)
            {
                const hcCSP_variableNode &var = *variables[j];
                if(*var.assigned)
                {
                    if(*var.assignedValue != combo.values[j])
                    {
                        breaker = true;
                        break;
                    }
                }
            }
            if(!breaker)
                return true;
        }
    }

    return false;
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

    constraints.removeElement(constraint);
    removeElement(constraint);
}

void hcCSP_graph::appendVariable(hcCSP_variableNode &variable){

    appendElement(variable);
    variables.appendElement(variable);
}

void hcCSP_graph::removeVariable(hcCSP_variableNode &variabel){

    variables.removeElement(variabel);
    removeElement(variabel);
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
    initialized = true;
}

bool hcCSP_graph::solve(){

    initialize();
    return(recursiveBacktracking(0));

}

bool hcCSP_graph::recursiveBacktracking(uint assPtr){

    if (assignments[assPtr].isComplete())
    {
        PRINTMSG(3, "solution found at depth " + to_string(assPtr));
        solution = std::make_unique<hcCSP_assignment>(assignments[assPtr]);
        return true;
    }

    // chronological backtracking: the first unassigned variable, its values in order, no propagation

    for(uint i=0;i<=variables.lastOccSlot;++i)
        if(variables.occupied[i])
            if(!*variables[i].assigned)
            {                
                hcCSP_variableNode &var = variables[i];
                for(uint j=0;j<var.initialDomain;++j)
                {
                    if(var.valuesAvailable[j])
                    {
                        if(var.isAssignmentAllowed(j))
                        {
                            auto newAssignment = std::make_unique<hcCSP_assignment>(assignments[assPtr]);
                            newAssignment->linkNodes();
                            assignments.appendElement(*newAssignment.release());
                            var.assign(j);
                            PRINTMSG(3, "depth " + to_string(assPtr) + ": " + var.name + " = " + to_string(j));
                            const bool result = recursiveBacktracking(assPtr + 1);
                            if(result)
                                return true;
                            PRINTMSG(3, "depth " + to_string(assPtr) + ": " + var.name + " = " + to_string(j) + " fails, backtracking");
                            assignments[assPtr].linkNodes();
                            assignments.removeElement(assignments[assPtr+1]);
                        }
                    }
                }
                return false;
            }    
    return false;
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
