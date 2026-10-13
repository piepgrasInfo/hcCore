#ifndef HCCSP_H
#define HCCSP_H

/*!	\file
 * 	\brief a constraint satisfaction solver on the plain graph of engine/math/hcGraph
 *
 * 	A problem is an hcCSP_graph of two kinds of node: **variables**, each with the domain {0, ..., n-1}, and
 * 	**constraints**, each listing the combinations of its variables' values it allows. A constraint's
 * 	neighbours are its variables, in the order they were connected; a variable's neighbours are its
 * 	constraints. solve() searches for an assignment of every variable that every constraint allows.
 *
 * 	**Where a variable's state lives.** Not in the variable: in an hcCSP_assignment, which holds, for every
 * 	variable, the values still available, whether it is assigned and to what. A variable holds pointers into
 * 	the assignment it is *linked* to (hcCSP_assignment::linkNodes()); the search copies the assignment at each
 * 	depth and relinks as it goes and backtracks.
 *
 * 	A separate project sharing the engine: it needs engine/math/hcGraph and engine/hcSet, nothing else. Its
 * 	example is engine/testEnv.cpp's testCSP(), the map colouring of Australia (Russell & Norvig).
 *
 * 	\todo solve() is chronological backtracking: the first unassigned variable, its values in order, no
 * 		  propagation. Arc consistency is here (hcCSP_graph::enforceArcConsistency()) but not used by the
 * 		  search; the minimum-remaining-values and least-constraining-value heuristics and unary constraints
 * 		  are not. Three functions are declared and not implemented (refactor/BUGS.md, X8).
 */

#include "engine/math/hcGraph.h"
#include "engine/hcSet.h"

#include <memory>
#include <span>
#include <vector>

/*!	\brief a node of a constraint satisfaction problem: the common base of variables and constraints
 *
 * 	A plain graph node (hcGraphNode_NdirNweight): a non-owning set of its neighbours. A copy is named
 * 	"<name> - copy" and has the same neighbours.
 */
class hcCSP_node : public hcGraphNode_NdirNweight{
public:

    hcCSP_node();	/*!< \brief a node named "noName_hcCSP_node", without neighbours	*/

    /*!	\brief prints the name to stdout	*/
    virtual void dump() const;
};

/*!	\brief a variable of a constraint satisfaction problem: its domain is {0, ..., initialDomain - 1}
 *
 * 	The three pointers link it to the hcCSP_assignment that holds its state; they are null until an
 * 	assignment links it (the hcCSP_assignment constructor, hcCSP_assignment::linkNodes()), and not owned.
 * 	assign(), unassign() and isAssignmentAllowed() need the link. A copy shares it.
 */
class hcCSP_variableNode : public hcCSP_node{
public:

    uint initialDomain          = 0;        /*!< \brief the domain's size: its values are 0 to initialDomain - 1	*/
    uint numValuesInDomain      = 0;        /*!< \brief how many values arc consistency has left					*/
    bool *valuesAvailable       = nullptr;  /*!< \brief linked: valuesAvailable[i] means i is still in the domain	*/
    bool domainChanged          = false;    /*!< \brief set when arc consistency removes a value; cleared when its neighbours have been revised against it	*/
    bool *assigned              = nullptr;  /*!< \brief linked: whether the variable is assigned					*/
    uint *assignedValue         = nullptr;  /*!< \brief linked: its value, if it is								*/

    hcCSP_variableNode();	/*!< \brief a variable named "noName_hcCSP_variableNode", with an empty domain	*/

    /*!	\brief a variable with a domain
     * 	\param	domainSize	the number of values, from 0; at least 1, or an error is reported and it stays empty
     */
    explicit hcCSP_variableNode(uint domainSize);

    /*!	\brief revises the other variable of every neighbouring binary constraint against this one, after this
     * 		   one's domain shrank
     * 	\return false as soon as a domain empties; true otherwise, with domainChanged cleared
     */
    bool enforceIncomingArcConsistency();

    /*!	\brief whether assigning a value would satisfy every neighbouring constraint, given the other variables
     * 		   assigned so far; the variable's state is restored
     * 	\param	value	the value to try
     * 	\return true if every constraint still has an allowed combination
     */
    [[nodiscard]] bool isAssignmentAllowed(uint value);

    /*!	\brief declared, **not implemented**: a call fails to link (refactor/BUGS.md, X8)
     * 	\return nothing
     */
    uint getLeastConstrainingValue();

    /*!	\brief assigns a value, in the linked assignment
     * 	\param	value	the value
     * 	\return false, with an error reported, when the value is outside the domain or no longer available
     */
    bool assign(uint value);

    /*!	\brief marks the variable unassigned; the value is kept	*/
    void unassign();

    /*!	\brief prints the name, the number of constraints and the domain to stdout	*/
    void dump() const override;
};

/*!	\brief one combination of values a constraint allows: values[j] for its j-th variable
 *
 * 	A value type. Constraints hold combinations by address (hcSet), not by value: the caller owns them.
 */
class hcCSP_allowedCombination{
public:

    std::vector<uint> values;	/*!< \brief one value per variable of the constraint, in its neighbour order	*/

    hcCSP_allowedCombination() = default;	/*!< \brief the empty combination	*/

    /*!	\brief a combination of values
     * 	\param	combination	the values, one per variable
     */
    explicit hcCSP_allowedCombination(std::span<const uint> combination);

    /*!	\brief the number of values
     * 	\return values.size()
     */
    [[nodiscard]] uint arity() const;

    /*!	\brief prints the values to stdout	*/
    void dump() const;
};

/*!	\brief a constraint of a constraint satisfaction problem: the combinations its variables may take
 *
 * 	Its neighbours are its variables — setNeighbor() refuses anything else — and initialize() takes them into
 * 	\c variables, in the order they were connected, which is the order of the values in each combination.
 * 	The combinations in \c relation are not owned, and a copy shares them. The arc-consistency functions
 * 	handle binary constraints only.
 */
class hcCSP_constraintNode : public hcCSP_node{
public:

    uint arity = 0;                                     /*!< \brief how many variables it constrains								*/
    hcSet<hcCSP_allowedCombination> relation{8};        /*!< \brief the allowed combinations, by address; not owned					*/
    std::vector<hcCSP_variableNode *> variables;        /*!< \brief its variables, set by initialize(); null before					*/
    bool initialized = false;                           /*!< \brief whether initialize() found exactly \c arity variables				*/

    /*!	\brief a constraint without variables or combinations
     * 	\param	numVariables	its arity
     */
    explicit hcCSP_constraintNode(uint numVariables);

    /*!	\brief takes the neighbours into \c variables; refuses, with an error and \c initialized false, when
     * 		   their number is not the arity
     */
    void initialize();

    /*!	\brief refused, with an error: a constraint's neighbours must be variables (hides the base's)
     * 	\param	other				the node that is not added
     * 	\param	setOtherNeighbor	ignored
     */
    void setNeighbor(
        hcGraphNode_NdirNweight &other, bool setOtherNeighbor = true);

    /*!	\brief connects a variable, the next in the order of the combinations' values
     * 	\param	other				the variable; not owned
     * 	\param	setOtherNeighbor	whether the variable gets this constraint as a neighbour too
     */
    void setNeighbor(
        hcCSP_variableNode &other, bool setOtherNeighbor = true);

    /*!	\brief whether a binary constraint allows a pair
     * 	\param	a	the first variable's value
     * 	\param	b	the second's
     * 	\return true if (a, b) is in the relation; false, with an error, when the arity is not 2
     */
    [[nodiscard]] bool binConsistencyCheck(uint a, uint b) const;

    /*!	\brief whether the constraint allows a combination
     * 	\param	values	one value per variable, in their order
     * 	\return true if the relation holds it
     */
    [[nodiscard]] bool consistencyCheck(std::span<const uint> values) const;

    /*!	\brief whether the variables assigned so far can still be completed to an allowed combination
     * 	\return true if some combination agrees with every assigned variable; unassigned ones may take any
     * 			value. Needs initialize() and linked variables
     */
    [[nodiscard]] bool consistencyCheck() const;

    /*!	\brief revises a variable against the other: removes from its domain every value no available value of
     * 		   the other supports
     * 	\param	fromNode	the variable to revise; one of this binary constraint's two
     * 	\return false when its domain empties, when the arity is not 2 or \p fromNode is not a variable of this
     * 			constraint (with an error); true otherwise
     */
    [[nodiscard]] bool enforceArcConsistencyFrom(hcCSP_variableNode *fromNode);

    /*!	\brief revises the other variable against one: enforceArcConsistencyFrom() the other
     * 	\param	toNode	one of this binary constraint's two variables
     * 	\return as enforceArcConsistencyFrom(); false, with an error, when \p toNode is not a variable of this one
     */
    [[nodiscard]] bool enforceArcConsistencyTo(hcCSP_variableNode *toNode);

    /*!	\brief revises both variables against each other
     * 	\return false when a domain empties or the arity is not 2
     */
    [[nodiscard]] bool enforceArcConsistency();

    /*!	\brief declared, **not implemented**: a call fails to link (refactor/BUGS.md, X8)	*/
    void enforceGeneralizedArcConsitency();

    /*!	\brief prints the arity, the variables once initialised and the allowed combinations to stdout	*/
    void dump() const override;
};

class hcCSP_assignment;

/*!	\brief a constraint satisfaction problem: its variables and constraints, and the search
 *
 * 	**Ownership.** The graph owns every node appended to it (hcGraph_NdirNweight is an hcSetStorage):
 * 	append heap-allocated nodes, and do not delete them. \c constraints and \c variables are non-owning views
 * 	by kind. It cannot be copied — it would have to copy its nodes as what they are — nor moved: a moved-from
 * 	hcSetStorage keeps its counters and crashes when destroyed (refactor/BUGS.md, found here).
 *
 * 	**The search** keeps one assignment per depth in \c assignments, depth d in slot d, and links the variables
 * 	to the one it is working on. After solve() they stay linked to its last one.
 */
class hcCSP_graph : public hcGraph_NdirNweight{
public:

    hcSet<hcCSP_constraintNode> constraints{16};    /*!< \brief the constraints, by address					*/
    hcSet<hcCSP_variableNode> variables{16};        /*!< \brief the variables, by address; the assignments' order	*/
    hcSetStorage<hcCSP_assignment> assignments;     /*!< \brief the search's assignments, one per depth; owned		*/
    bool initialized = false;                       /*!< \brief whether initialize() has run						*/
    std::unique_ptr<hcCSP_assignment> solution;     /*!< \brief the solution solve() found; null before or without	*/

    hcCSP_graph();	/*!< \brief an empty problem named "noName_hcCSP_graph"	*/

    hcCSP_graph(const hcCSP_graph &other) = delete;
    hcCSP_graph(hcCSP_graph &&other) = delete;

    ~hcCSP_graph() override;	/*!< \brief deletes the nodes, the assignments and the solution	*/

    hcCSP_graph &operator=(const hcCSP_graph &other) = delete;
    hcCSP_graph &operator=(hcCSP_graph &&other) = delete;

    /*!	\brief adds a constraint, taking ownership
     * 	\param	constraint	a heap-allocated constraint, with its variables connected
     */
    void appendConstraint(hcCSP_constraintNode &constraint);

    /*!	\brief removes a constraint and deletes it
     * 	\param	constraint	one appended before
     */
    void removeConstraint(hcCSP_constraintNode &constraint);

    /*!	\brief adds a variable, taking ownership
     * 	\param	variable	a heap-allocated variable
     */
    void appendVariable(hcCSP_variableNode &variable);

    /*!	\brief removes a variable and deletes it
     * 	\param	variable	one appended before
     */
    void removeVariable(hcCSP_variableNode &variable);

    /*!	\brief arc consistency over the whole problem (AC-3): revises every constraint, then every variable's
     * 		   neighbours while some domain changed
     * 	\return false as soon as a domain empties. Needs linked variables: initialize() first
     */
    [[nodiscard]] bool enforceArcConsistency();

    /*!	\brief declared, **not implemented**: a call fails to link (refactor/BUGS.md, X8)
     * 	\return nothing
     */
    bool solutionReachable();

    /*!	\brief starts a search: discards the solution and the assignments, makes the first assignment — every
     * 		   domain full, nothing assigned — and links the variables to it
     */
    void initialize();

    /*!	\brief searches for an assignment every constraint allows
     * 	\return true, with \c solution set, if there is one
     */
    bool solve();

    /*!	\brief the search from a depth: chronological backtracking
     * 	\param	assPtr	the depth, the slot of its assignment in \c assignments
     * 	\return true if a solution was found below it
     */
    [[nodiscard]] bool recursiveBacktracking(uint assPtr);

    /*!	\brief prints the name to stdout	*/
    void dump() const;
};

/*!	\brief the state of every variable at one point of the search: what is available, assigned, and to what
 *
 * 	Per variable, in the order of the problem's variable set: a flag, a value, and a slice of \c domains that
 * 	starts at its offset. The variables' pointers point into \c assigned and \c domains, which is why those two
 * 	are arrays of `bool` behind a unique_ptr — a std::vector<bool> has no addressable elements. The variable
 * 	nodes are not owned.
 *
 * 	Copies are deep and unlinked: linkNodes() makes one current. A moved-from assignment is empty.
 */
class hcCSP_assignment{
public:

    uint numVariables = 0;                          /*!< \brief how many variables									*/
    std::vector<hcCSP_variableNode *> variables;    /*!< \brief the variables; not owned								*/
    std::vector<uint> offsets;                      /*!< \brief where each variable's slice of \c domains starts		*/
    std::unique_ptr<bool[]> assigned;               /*!< \brief per variable, whether it is assigned (numVariables)	*/
    std::vector<uint> assignedValues;               /*!< \brief per variable, its value if it is						*/
    uint numDomainBools = 0;                        /*!< \brief the sum of the domains' sizes							*/
    std::unique_ptr<bool[]> domains;                /*!< \brief every variable's available values, one after another	*/

    hcCSP_assignment() = default;	/*!< \brief the assignment of no variables	*/

    /*!	\brief the first assignment of a search: every domain full, nothing assigned; links the variables to it
     * 	\param	nodes	the variables
     */
    explicit hcCSP_assignment(const hcSet<hcCSP_variableNode> &nodes);

    /*!	\brief a deep copy, not linked
     * 	\param	other	the assignment to copy
     */
    hcCSP_assignment(const hcCSP_assignment &other);

    /*!	\brief a move; \p other is left empty
     * 	\param	other	the assignment to move from
     */
    hcCSP_assignment(hcCSP_assignment &&other) noexcept;

    ~hcCSP_assignment() = default;	/*!< \brief frees the arrays; a variable still linked to them is left dangling	*/

    /*!	\brief copy and move assignment, by copy-and-swap
     * 	\param	other	the assignment to take the state of
     * 	\return	this assignment
     */
    hcCSP_assignment &operator=(hcCSP_assignment other) noexcept;

    /*!	\brief exchanges the state of two assignments
     * 	\param	other	the other assignment
     */
    void swap(hcCSP_assignment &other) noexcept;

    /*!	\brief whether every variable is assigned
     * 	\return true for an assignment of no variables
     */
    [[nodiscard]] bool isComplete() const;

    /*!	\brief points every variable at this assignment's state	*/
    void linkNodes();

    /*!	\brief prints every variable's name and value to stdout	*/
    void dump() const;
};

#endif
