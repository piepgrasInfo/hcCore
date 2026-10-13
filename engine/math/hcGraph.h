#ifndef HCGRAPH_H
#define HCGRAPH_H

/*!	\file
 * 	\brief graphs on the slot containers: a node is the set of its edges
 *
 * 	Two flavours. The **weighted, directed** node (`_YdirYweight`) owns one hcGraphNodeStruct_YdirYweight per
 * 	edge; the A* search in engine/hcNode walks it. The **plain** node (`_NdirNweight`) is a non-owning set of
 * 	its neighbours; the constraint solver in engine/hcCSP derives from it. Each has an owning graph. Edges are
 * 	set from both ends unless asked otherwise. Nothing here is synchronised.
 */

#include "engine/hcSet.h"

#include <string>

class hcGraphNode_YdirYweight;

/*!	\brief one edge of a weighted, directed node: its weight, its direction, and the node at the other end	*/
struct hcGraphNodeStruct_YdirYweight{

    float edgeWeight = 0.0f;                    /*!< \brief the edge's cost, the same from both ends					*/
    int edgeDir = 0;                            /*!< \brief as seen from the node holding it: -1 incoming, 0 both, 1 outgoing	*/
    hcGraphNode_YdirYweight *neighbor = nullptr;/*!< \brief the node at the other end; not owned						*/
};

/*!	\brief a node of a weighted, directed graph: an owning set of its edges
 *
 * 	Each edge is an hcGraphNodeStruct_YdirYweight the node owns (hcSetStorage); its neighbour is not owned
 * 	and must outlive it. setNeighbor() records an edge at both ends, the direction reversed at the other.
 * 	Copies deep-copy the edge structs, which point at the same neighbours — the neighbours do not point back
 * 	at the copy.
 */
class hcGraphNode_YdirYweight : public hcSetStorage<hcGraphNodeStruct_YdirYweight>{
public:

    std::string name = "noName";    /*!< \brief a label, for dumps and debugging							*/
    float forwardCost = 0.0f;       /*!< \brief the A* heuristic: estimated cost from here to the goal (hcNode)	*/

    /*!	\brief a node without edges
     * 	\param	numMaxNeighbors	the initial number of edge slots; the set grows past it
     */
    explicit hcGraphNode_YdirYweight(uint numMaxNeighbors);

    /*!	\brief the number of edges
     * 	\return	how many edge slots are occupied
     */
    [[nodiscard]] uint numNeighbors() const;

    /*!	\brief sets the label
     * 	\param	newName	the label
     */
    void setName(const std::string &newName);

    /*!	\brief adds an edge to another node
     * 	\param	other				the node at the other end; not owned
     * 	\param	edgeWeight			the edge's cost
     * 	\param	edgeDir				as seen from this node: -1 incoming, 0 both, 1 outgoing
     * 	\param	setOtherNeighbor	whether to add the edge at \p other too, its direction reversed
     * 	\return	the edge's slot in this node
     */
    int setNeighbor(hcGraphNode_YdirYweight *other, float edgeWeight, int edgeDir, bool setOtherNeighbor = true);

    /*!	\brief the edges that can be left by
     * 	\return	the number of outgoing edges and edges in both directions
     */
    [[nodiscard]] uint getNumOutgoingEdges() const;

    /*!	\brief the edges that can be arrived by
     * 	\return	the number of incoming edges and edges in both directions
     */
    [[nodiscard]] uint getNumIncomingEdges() const;

    /*!	\brief the edges in both directions
     * 	\return	their number
     */
    [[nodiscard]] uint getNumOmnidirectionalEdges() const;

    /*!	\brief prints the label, the count, the heuristic and every edge to stdout; hides hcSet::dump()	*/
    void dump() const;
};

/*!	\brief a weighted, directed graph: an owning set of its nodes
 *
 * 	What it holds it deletes (hcSetStorage): append heap-allocated nodes only.
 */
class hcGraph_YdirYweight : public hcSetStorage<hcGraphNode_YdirYweight>{
public:

    std::string name;	/*!< \brief a label	*/

    /*!	\brief an empty graph
     * 	\param	numNodes	the initial number of node slots; the set grows past it
     */
    explicit hcGraph_YdirYweight(uint numNodes);
};

/*!	\brief a node of a plain graph: a non-owning set of its neighbours
 *
 * 	setNeighbor() and removeNeighbor() act on both ends unless asked otherwise. The same neighbour can be
 * 	added twice (hcSet compares addresses and allows duplicates). A copy is named "<name> - copy" and has
 * 	the same neighbours, which do not point back at it; assignment copies the name as it is.
 */
class hcGraphNode_NdirNweight : public hcSet<hcGraphNode_NdirNweight>{
public:

    std::string name = "noName_graphNode_NdirNweight";	/*!< \brief a label, for dumps and debugging	*/

    hcGraphNode_NdirNweight();	/*!< \brief a node without neighbours, room for 10	*/

    /*!	\brief a copy with the same neighbours, named "<name> - copy"
     * 	\param	other	the node to copy
     */
    hcGraphNode_NdirNweight(const hcGraphNode_NdirNweight &other);

    /*!	\brief a move
     * 	\param	other	the node to move from
     */
    hcGraphNode_NdirNweight(hcGraphNode_NdirNweight &&other) noexcept = default;

    ~hcGraphNode_NdirNweight() override = default;	/*!< \brief forgets the neighbours; they are not owned	*/

    /*!	\brief copy assignment, the name included as it is
     * 	\param	other	the node to copy
     * 	\return	this node
     */
    hcGraphNode_NdirNweight &operator=(const hcGraphNode_NdirNweight &other) = default;

    /*!	\brief move assignment
     * 	\param	other	the node to move from
     * 	\return	this node
     */
    hcGraphNode_NdirNweight &operator=(hcGraphNode_NdirNweight &&other) noexcept = default;

    /*!	\brief the number of neighbours
     * 	\return	how many slots are occupied, duplicates counted
     */
    [[nodiscard]] uint numNeighbors() const;

    /*!	\brief sets the label
     * 	\param	newName	the label
     */
    void setName(const std::string &newName);

    /*!	\brief adds a neighbour
     * 	\param	other				the neighbour; not owned
     * 	\param	setOtherNeighbor	whether to add this node to \p other's neighbours too
     */
    void setNeighbor(
            hcGraphNode_NdirNweight &other, bool setOtherNeighbor = true);

    /*!	\brief removes a neighbour, once
     * 	\param	other				the neighbour
     * 	\param	setOtherNeighbor	whether to remove this node from \p other's neighbours too
     */
    void removeNeighbor(
            hcGraphNode_NdirNweight &other, bool setOtherNeighbor = true);
};

/*!	\brief a plain graph: an owning set of its nodes
 *
 * 	What it holds it deletes (hcSetStorage): append heap-allocated nodes only.
 */
class hcGraph_NdirNweight : public hcSetStorage<hcGraphNode_NdirNweight>{
public:

    std::string name;	/*!< \brief a label	*/

    hcGraph_NdirNweight();	/*!< \brief an empty graph, room for 16 nodes	*/
};

#endif
