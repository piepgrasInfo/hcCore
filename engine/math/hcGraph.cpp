#include "engine/math/hcGraph.h"

#include <cstdio>
#include <memory>

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcGraphNode_YdirYweight
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------


hcGraphNode_YdirYweight::hcGraphNode_YdirYweight(uint numMaxNeighbors) :
    hcSetStorage<hcGraphNodeStruct_YdirYweight>(numMaxNeighbors)
{}

uint hcGraphNode_YdirYweight::numNeighbors() const{

    return numOccupiedSlots;
}

void hcGraphNode_YdirYweight::setName(const std::string &newName){

    name = newName;
}

int hcGraphNode_YdirYweight::setNeighbor(
        hcGraphNode_YdirYweight *other, float edgeWeight, int edgeDir, bool setOtherNeighbor){

    auto edge = std::make_unique<hcGraphNodeStruct_YdirYweight>(hcGraphNodeStruct_YdirYweight{edgeWeight, edgeDir, other});
    const int result = appendElement(*edge.release());     // hcSetStorage owns it from here; appending never fails

    if(setOtherNeighbor)
    {
        const int reverse = edgeDir == -1 ? 1 : edgeDir == 1 ? -1 : edgeDir;
        other->setNeighbor(this, edgeWeight, reverse, false);
    }

    return result;
}

uint hcGraphNode_YdirYweight::getNumIncomingEdges() const{

    uint result = 0;

    for(uint i=0;i<numMaxSlots && i<=lastOccSlot;++i)
        if(occupied[i])
            if(elements[i]->edgeDir <= 0)
                ++result;

    return result;
}

uint hcGraphNode_YdirYweight::getNumOutgoingEdges() const{

    uint result = 0;

    for(uint i=0;i<numMaxSlots && i<=lastOccSlot;++i)
        if(occupied[i])
            if(elements[i]->edgeDir >= 0)
                ++result;

    return result;
}

uint hcGraphNode_YdirYweight::getNumOmnidirectionalEdges() const{

    uint result = 0;

    for(uint i=0;i<numMaxSlots && i<=lastOccSlot;++i)
        if(occupied[i])
            if(elements[i]->edgeDir == 0)
                ++result;

    return result;
}

void hcGraphNode_YdirYweight::dump() const{

    printf("Dumping hcDirectedGaphNode %s\n", name.c_str());
    printf("numNeighbors: %u, forwardCost: %E\n", numNeighbors(), forwardCost);
    fflush(stdout);
    for(uint i=0;i<numMaxSlots;++i)
        if(occupied[i])
            printf("Neighbor slot %u: dir: %i, weight: %E, neighborName: %s\n",
                   i, elements[i]->edgeDir, elements[i]->edgeWeight, elements[i]->neighbor->name.c_str());
}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcGraphNode_NdirNweight
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

hcGraphNode_NdirNweight::hcGraphNode_NdirNweight() :
    hcSet<hcGraphNode_NdirNweight>(10)
{}

hcGraphNode_NdirNweight::hcGraphNode_NdirNweight(const hcGraphNode_NdirNweight &other) :
    hcSet<hcGraphNode_NdirNweight>(other),
    name(other.name + " - copy")
{}

uint hcGraphNode_NdirNweight::numNeighbors() const{

    return numOccupiedSlots;
}

void hcGraphNode_NdirNweight::setName(const std::string &newName){

    name = newName;
}


void hcGraphNode_NdirNweight::setNeighbor(
        hcGraphNode_NdirNweight &other, bool setOtherNeighbor){

    hcSet<hcGraphNode_NdirNweight>::appendElement(other);
    if(setOtherNeighbor)
        other.appendElement(*this);
}

void hcGraphNode_NdirNweight::removeNeighbor(
        hcGraphNode_NdirNweight &other, bool setOtherNeighbor){

    removeElement(other);
    if(setOtherNeighbor)
        other.removeElement(*this);
}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcGraph_YdirYweight
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

hcGraph_YdirYweight::hcGraph_YdirYweight(uint numNodes) :
    hcSetStorage<hcGraphNode_YdirYweight>(numNodes)
{}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                          hcGraph_NdirNweight
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

hcGraph_NdirNweight::hcGraph_NdirNweight() :
    hcSetStorage<hcGraphNode_NdirNweight>(16)
{}
