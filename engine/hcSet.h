#ifndef HCSET_H
#define HCSET_H

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "engine/hcTools.h"

/*!	\file
 * 	\brief the slot containers: hcSet, hcSetStorage and hcDualSet
 *
 * 	Three variations on one idea — a slot array where an index, once handed out, keeps referring to
 * 	the same object until it is removed. hcSet does not own what it holds, hcSetStorage does, and
 * 	hcDualSet pairs every element with a second object. All three store addresses and compare by
 * 	address, so none of them is a set in the mathematical sense: the same object can go in twice and
 * 	nothing is ordered.
 *
 * 	\todo The `occupied` array is redundant — a slot is occupied exactly when `elements[i]` is not
 * 	nullptr, and every write to one is paired with a write to the other. Removing it would touch the
 * 	53 places that read `set.occupied[i]` directly, which is a change of its own.
 */

//------------------------------------------------------------------------------------------------------------
//
//                          hcSet<T>
//
//------------------------------------------------------------------------------------------------------------

/*!	\brief a slot array of non-owning pointers, where an index stays valid until it is removed
 *
 * 	**What it is.** Not a set: it holds addresses, allows the same object twice, and keeps no order.
 * 	What it gives that a std::vector does not is a *stable integer slot*: appendElement() returns an
 * 	index, that index keeps referring to the same object until it is removed, and removing leaves a
 * 	hole that the next append fills. The scene graph, the graph code and the Delaunay triangulation
 * 	all hold on to those indices.
 *
 * 	**Ownership.** hcSet does not own anything. It stores `T*` and the pointees must outlive it.
 * 	hcSetStorage is the owning variant: same interface, but it deletes what it holds.
 *
 * 	**How to walk it.** Slots can be empty, so the loop is over slots, not elements:
 * 	\code
 * 	for(uint i = 0; i <= set.lastOccSlot; ++i)
 * 		if(set.isSlotOccupied(i))
 * 			use(set[i]);
 * 	\endcode
 *
 * 	**Growth.** The container is never left full: the append that takes the last free slot doubles
 * 	the capacity before returning, so firstFreeSlot always points at a usable slot.
 *
 * 	**Constness.** operator[] is const and returns a mutable `T&` on purpose — a const hcSet means
 * 	the *set* of pointers cannot change, not that the objects behind them are const.
 *
 * 	**Threads.** None of this is synchronised.
 */
template <class T>
class hcSet{
public:

    uint numMaxSlots        = 0;	/*!< \brief how many slots exist, occupied or not					*/
    uint numOccupiedSlots   = 0;	/*!< \brief how many slots hold an element							*/
    uint numFreeSlots       = 0;	/*!< \brief how many slots are empty								*/
    uint firstFreeSlot      = 0;	/*!< \brief lowest empty slot: where the next append goes			*/
    uint lastOccSlot        = 0;	/*!< \brief highest occupied slot; the upper bound for iteration		*/
    std::vector<T*> elements;		/*!< \brief one entry per slot, nullptr where the slot is empty		*/
    std::vector<bool> occupied;		/*!< \brief whether each slot holds an element						*/

    /*!	\brief a set with room for a given number of elements
     * 	\param	numSlots		how many slots to start with; it grows as needed
     */
    explicit hcSet(uint numSlots = 4);

    /*!	\brief copies the slots, sharing the pointees; hcSet owns nothing
     * 	\param	other			the set to copy
     */
    hcSet(const hcSet<T> &other) = default;

    /*!	\brief takes over another set's slot array
     * 	\param	other			the set to move from, left empty
     */
    hcSet(hcSet<T> &&other) noexcept;

    /*!	\brief copies the slots, sharing the pointees
     * 	\param	other			the set to copy
     * 	\return this set
     */
    hcSet<T> &operator=(const hcSet<T> &other) = default;

    /*!	\brief takes over another set's slot array
     * 	\param	other			the set to move from, left empty
     * 	\return this set
     */
    hcSet<T> &operator=(hcSet<T> &&other) noexcept;

    virtual ~hcSet() = default;
    	/*!< \brief destroys nothing it holds														*/

    /*!	\brief the element in a slot
     * 	\param	n				the slot
     * 	\return the element there
     * 	\throw	std::out_of_range if the slot does not exist or is empty
     */
    T &operator[](uint n) const;

    void clear();
    	/*!< \brief removes every element and releases the slots, leaving the set empty and capacity 0	*/

    void initNULL();
    	/*!< \brief resets every counter and drops the slot array without removing elements first		*/

    /*!	\brief discards the contents and starts again with a given number of slots
     * 	\param	numSlots		how many slots to allocate
     */
    void init(uint numSlots);

    /*!	\brief adds empty slots at the end
     * 	\param	numNewElements	how many to add; 0 is treated as 1
     */
    virtual void expand(uint numNewElements);

    /*!	\brief the slot an object sits in, compared by address
     * 	\param	object			the object to look for
     * 	\return its slot, or -1 if this set does not hold it
     */
    [[nodiscard]] virtual int findElement(const T &object) const;

    /*!	\brief whether this set holds an object, compared by address
     * 	\param	object			the object to look for
     * 	\return whether it is here
     */
    [[nodiscard]] virtual bool hasElement(const T &object) const;

    /*!	\brief whether a slot holds an element
     * 	\param	n				the slot
     * 	\return whether it is occupied; false, with a message, if the slot does not exist
     */
    [[nodiscard]] virtual bool isSlotOccupied(uint n) const;

    /*!	\brief puts an object in the lowest free slot, growing the set if it was full
     * 	\param	object			the object; the set stores its address and does not copy it
     * 	\return the slot it went into
     */
    int appendElement(T &object);

    /*!	\brief puts an object in one specific slot
     * 	\param	object			the object; the set stores its address
     * 	\param	pos				the slot to use
     * 	\return false, with a message, if that slot does not exist or is already occupied
     */
    bool appendElementAtPos(T &object, uint pos);

    /*!	\brief takes an object out, leaving its slot empty
     * 	\param	object			the object to remove, found by address
     * 	\return the slot it was in, or -1 if this set did not hold it
     */
    virtual int removeElement(T &object);

    /*!	\brief the element in a slot, as operator[]
     * 	\param	num				the slot
     * 	\return the element there
     * 	\throw	std::out_of_range if the slot does not exist or is empty
     */
    T &elementAt(uint num);

    void dump() const;
    	/*!< \brief writes the slot counters to stdout, for debugging									*/

protected:

    void advanceFirstFreeSlot();
    	/*!< \brief moves firstFreeSlot up to the next empty slot, or to numMaxSlots if there is none	*/

    void recomputeLastOccupiedSlot();
    	/*!< \brief moves lastOccSlot down to the highest occupied slot									*/
};

template <class T>
hcSet<T>::hcSet(uint numSlots)
{
    init(numSlots);
}

// the counters go with the slots: a defaulted move took the vectors and copied the counters, so the moved-from set
// went on claiming its slots - and hcSetStorage's destructor walked an empty slot array
template <class T>
hcSet<T>::hcSet(hcSet<T> &&other) noexcept :
    numMaxSlots(std::exchange(other.numMaxSlots, 0)),
    numOccupiedSlots(std::exchange(other.numOccupiedSlots, 0)),
    numFreeSlots(std::exchange(other.numFreeSlots, 0)),
    firstFreeSlot(std::exchange(other.firstFreeSlot, 0)),
    lastOccSlot(std::exchange(other.lastOccSlot, 0)),
    elements(std::move(other.elements)),
    occupied(std::move(other.occupied))
{
    other.elements.clear();						// moved from: valid, unspecified - empty, as its counters say
    other.occupied.clear();
}

template <class T>
hcSet<T> &hcSet<T>::operator=(hcSet<T> &&other) noexcept
{
    if(this == &other)
        return *this;

    numMaxSlots			= std::exchange(other.numMaxSlots, 0);
    numOccupiedSlots	= std::exchange(other.numOccupiedSlots, 0);
    numFreeSlots		= std::exchange(other.numFreeSlots, 0);
    firstFreeSlot		= std::exchange(other.firstFreeSlot, 0);
    lastOccSlot			= std::exchange(other.lastOccSlot, 0);
    elements			= std::move(other.elements);
    occupied			= std::move(other.occupied);
    other.elements.clear();
    other.occupied.clear();
    return *this;
}

template <class T>
T &hcSet<T>::operator[](uint n) const
{
    if(n >= numMaxSlots || !occupied[n])
        throw std::out_of_range("hcSet::operator[]: slot " + std::to_string(n) + " does not exist or is empty");

    return *elements[n];
}

template <class T>
void hcSet<T>::clear()
{
    for(uint i=0; i<numMaxSlots; ++i)
        if(occupied[i])
            removeElement(*elements[i]);		// virtual: hcSetStorage deletes, hcSet only forgets

    initNULL();
}

template <class T>
void hcSet<T>::initNULL()
{
    numMaxSlots			= 0;
    numOccupiedSlots	= 0;
    numFreeSlots		= 0;
    firstFreeSlot		= 0;
    lastOccSlot			= 0;

    elements.clear();
    occupied.clear();
}

template <class T>
void hcSet<T>::init(uint numSlots)
{
    clear();

    elements.assign(numSlots, nullptr);
    occupied.assign(numSlots, false);

    numMaxSlots			= numSlots;
    numOccupiedSlots	= 0;
    numFreeSlots		= numSlots;
    firstFreeSlot		= 0;
    lastOccSlot			= 0;
}

template <class T>
void hcSet<T>::advanceFirstFreeSlot()
{
    // the old code wrote `while(occupied[++firstFreeSlot] && firstFreeSlot < numMaxSlots);`, which
    // reads the slot before it checks the bound and so ran past the array when the set was full
    while(firstFreeSlot < numMaxSlots && occupied[firstFreeSlot])
        ++firstFreeSlot;
}

template <class T>
void hcSet<T>::recomputeLastOccupiedSlot()
{
    while(lastOccSlot > 0 && !occupied[lastOccSlot])
        --lastOccSlot;
}

template <class T>
void hcSet<T>::expand(uint numNewElements)
{
    if(numNewElements == 0)
        numNewElements = 1;

    const uint newNumSlots = numMaxSlots + numNewElements;

    elements.resize(newNumSlots, nullptr);
    occupied.resize(newNumSlots, false);

    numMaxSlots		= newNumSlots;
    numFreeSlots	+= numNewElements;

    advanceFirstFreeSlot();
}

template <class T>
int hcSet<T>::findElement(const T &object) const
{
    for(uint i=0; i<numMaxSlots && i<=lastOccSlot; ++i)
        if(occupied[i] && elements[i] == &object)
            return static_cast<int>(i);

    return -1;
}

template <class T>
bool hcSet<T>::hasElement(const T &object) const
{
    return findElement(object) > -1;
}

template <class T>
bool hcSet<T>::isSlotOccupied(uint n) const
{
    if(n >= numMaxSlots)
    {
        PRINTERR("slot " + std::to_string(n) + " does not exist (" + std::to_string(numMaxSlots) + " slots)");
        return false;
    }

    return occupied[n];
}

template <class T>
int hcSet<T>::appendElement(T &object)
{
    if(numFreeSlots == 0 || firstFreeSlot >= numMaxSlots)
        expand(numMaxSlots);							// no slot to write to: make some first

    const uint retval	= firstFreeSlot;
    elements[retval]	= &object;
    occupied[retval]	= true;
    --numFreeSlots;
    ++numOccupiedSlots;

    if(retval > lastOccSlot)
        lastOccSlot = retval;

    if(numFreeSlots == 0)
        expand(numMaxSlots);							// never leave the set full
    else
        advanceFirstFreeSlot();

    return static_cast<int>(retval);
}

template <class T>
bool hcSet<T>::appendElementAtPos(T &object, uint pos)
{
    if(pos >= numMaxSlots)
    {
        PRINTERR("slot " + std::to_string(pos) + " does not exist (" + std::to_string(numMaxSlots) + " slots)");
        return false;
    }

    if(occupied[pos])
    {
        PRINTERR("slot " + std::to_string(pos) + " is already occupied");
        return false;
    }

    elements[pos] = &object;
    occupied[pos] = true;
    --numFreeSlots;
    ++numOccupiedSlots;

    if(pos > lastOccSlot)
        lastOccSlot = pos;

    // the old code only advanced firstFreeSlot while free slots remained, so filling the last one
    // left firstFreeSlot pointing at an occupied slot and the next appendElement overwrote it
    if(pos == firstFreeSlot)
        advanceFirstFreeSlot();

    return true;
}

template <class T>
int hcSet<T>::removeElement(T &object)
{
    for(uint i=0; i<numMaxSlots && i<=lastOccSlot; ++i)
        if(occupied[i] && elements[i] == &object)
        {
            elements[i] = nullptr;
            occupied[i] = false;
            ++numFreeSlots;
            --numOccupiedSlots;

            if(i < firstFreeSlot)
                firstFreeSlot = i;

            if(lastOccSlot == i)
                recomputeLastOccupiedSlot();

            return static_cast<int>(i);
        }

    return -1;
}

template <class T>
T &hcSet<T>::elementAt(uint num)
{
    return this->operator[](num);
}

template <class T>
void hcSet<T>::dump() const
{
    PRINTMSG(0, "hcSet: " + std::to_string(numOccupiedSlots) + " of " + std::to_string(numMaxSlots)
    		+ " slots occupied, highest occupied " + std::to_string(lastOccSlot));
}

//------------------------------------------------------------------------------------------------------------
//
//                          hcSetStorage<T>
//
//------------------------------------------------------------------------------------------------------------

/*!	\brief an hcSet that owns what it holds
 *
 * 	Same slot semantics as hcSet, but removeElement() destroys the element, the destructor destroys
 * 	whatever is left, and copying deep-copies through `T`'s copy constructor. extractElement() is
 * 	the way to hand one element back out without destroying it.
 *
 * 	\warning Assigning one of these through an `hcSet<T>&` uses the base's assignment, which copies
 * 			 the pointers without copying the objects — and then two owners free the same memory.
 * 			 The base assignment is not virtual, so the compiler cannot prevent it.
 */
template <class T>
class hcSetStorage : public hcSet<T>{
public:

    /*!	\brief an owning set with room for a given number of elements
     * 	\param	numSlots		how many slots to start with
     */
    explicit hcSetStorage(uint numSlots = 1);

    /*!	\brief copies every element through T's copy constructor
     * 	\param	other			the set to copy
     */
    hcSetStorage(const hcSetStorage<T> &other);

    /*!	\brief takes over another set's elements
     * 	\param	other			the set to move from, left empty
     */
    hcSetStorage(hcSetStorage<T> &&other) noexcept = default;

    ~hcSetStorage() override;
    	/*!< \brief destroys everything still held													*/

    /*!	\brief copies every element through T's copy constructor
     * 	\param	other			the set to copy
     * 	\return this set
     */
    hcSetStorage<T> &operator=(const hcSetStorage<T> &other);

    /*!	\brief takes over another set's elements
     * 	\param	other			the set to move from, left empty
     * 	\return this set
     */
    hcSetStorage<T> &operator=(hcSetStorage<T> &&other) noexcept;

    /*!	\brief takes an element out and destroys it
     * 	\param	object			the element to remove, found by address
     * 	\return the slot it was in, or -1 if this set did not hold it
     */
    int removeElement(T &object) override;

    /*!	\brief takes an element out without destroying it, handing ownership to the caller
     * 	\param	object			the element to extract, found by address
     * 	\return whether it was here; the caller must delete it afterwards
     */
    bool extractElement(T &object);
};

template <class T>
hcSetStorage<T>::hcSetStorage(uint numSlots) : hcSet<T>(numSlots){}

template <class T>
hcSetStorage<T>::hcSetStorage(const hcSetStorage<T> &other) : hcSet<T>(other.numMaxSlots)
{
    *this = other;
}

template <class T>
hcSetStorage<T>::~hcSetStorage()
{
    this->clear();
}

template <class T>
hcSetStorage<T> &hcSetStorage<T>::operator=(const hcSetStorage<T> &other)
{
    if(this == &other)
        return *this;

    this->init(other.numMaxSlots);

    for(uint i=0; i<this->numMaxSlots; ++i)
    {
        this->occupied[i] = other.occupied[i];
        this->elements[i] = other.occupied[i] ? new T(*other.elements[i]) : nullptr;
    }

    this->numOccupiedSlots	= other.numOccupiedSlots;
    this->numFreeSlots		= other.numFreeSlots;
    this->firstFreeSlot		= other.firstFreeSlot;
    this->lastOccSlot		= other.lastOccSlot;

    return *this;
}

template <class T>
hcSetStorage<T> &hcSetStorage<T>::operator=(hcSetStorage<T> &&other) noexcept
{
    if(this == &other)
        return *this;

    this->clear();									// what it owned goes first: a defaulted move leaked it
    hcSet<T>::operator=(static_cast<hcSet<T> &&>(other));
    return *this;
}

template <class T>
int hcSetStorage<T>::removeElement(T &object)
{
    const int pos = hcSet<T>::removeElement(object);	// clears the slot and the bookkeeping

    if(pos >= 0)
        delete &object;									// ...and this set owned it

    return pos;
}

template <class T>
bool hcSetStorage<T>::extractElement(T &object)
{
    return hcSet<T>::removeElement(object) >= 0;		// the base forgets it without deleting
}

//------------------------------------------------------------------------------------------------------------
//
//                          hcDualSet<T1, T2>
//
//------------------------------------------------------------------------------------------------------------

/*!	\brief an hcSet that pairs every element with a second object
 *
 * 	The slots of the base hold the `T1`s; a parallel array holds one `T2*` per slot. Neither is
 * 	owned. getOtherObject() is the lookup the pairing exists for.
 */
template <class T1, class T2>
class hcDualSet : public hcSet<T1>{
public:

    std::vector<T2*> otherElements;	/*!< \brief one entry per slot, the partner of elements[i]		*/

    /*!	\brief a paired set with room for a given number of pairs
     * 	\param	numSlots		how many slots to start with
     */
    explicit hcDualSet(uint numSlots = 1);

    /*!	\brief copies the slots, sharing both sides of every pair
     * 	\param	other			the set to copy
     */
    hcDualSet(const hcDualSet<T1, T2> &other) = default;

    /*!	\brief takes over another set's pairs
     * 	\param	other			the set to move from, left empty
     */
    hcDualSet(hcDualSet<T1, T2> &&other) noexcept = default;

    /*!	\brief copies the slots, sharing both sides of every pair
     * 	\param	other			the set to copy
     * 	\return this set
     */
    hcDualSet<T1, T2> &operator=(const hcDualSet<T1, T2> &other) = default;

    /*!	\brief takes over another set's pairs
     * 	\param	other			the set to move from, left empty
     * 	\return this set
     */
    hcDualSet<T1, T2> &operator=(hcDualSet<T1, T2> &&other) noexcept;

    ~hcDualSet() override = default;
    	/*!< \brief owns neither side of any pair													*/

    void clear();
    	/*!< \brief removes every pair and releases the slots											*/

    void initNULL();
    	/*!< \brief resets the counters and drops both arrays											*/

    /*!	\brief discards the contents and starts again with a given number of slots
     * 	\param	numSlots		how many slots to allocate
     */
    void init(uint numSlots);

    /*!	\brief grows both arrays together
     * 	\param	numNewElements	how many slots to add
     */
    void expand(uint numNewElements) override;

    /*!	\brief the partner of an element
     * 	\param	object			the T1 to look up, by address
     * 	\return its T2, or nullptr if this set does not hold the T1
     */
    [[nodiscard]] T2 *getOtherObject(const T1 &object) const;

    /*!	\brief adds a pair
     * 	\param	object			the T1; the set stores its address
     * 	\param	otherObject		the T2 to pair with it
     * 	\return the slot the pair went into
     */
    int appendElement(T1 &object, T2 &otherObject);

    /*!	\brief removes a pair
     * 	\param	object			the T1 to remove, by address
     * 	\return the slot it was in, or -1 if this set did not hold it
     */
    int removeElement(T1 &object) override;
};

template <class T1, class T2>
hcDualSet<T1, T2>::hcDualSet(uint numSlots) : hcSet<T1>(numSlots)
{
    otherElements.assign(numSlots, nullptr);
}

// a set moved onto itself stays as it is: the base returns early then, and a defaulted assignment went on to move the
// partners onto themselves, which left the slots without them
template <class T1, class T2>
hcDualSet<T1, T2> &hcDualSet<T1, T2>::operator=(hcDualSet<T1, T2> &&other) noexcept
{
    if(this == &other)
        return *this;

    hcSet<T1>::operator=(static_cast<hcSet<T1> &&>(other));
    otherElements = std::move(other.otherElements);
    other.otherElements.clear();
    return *this;
}

template <class T1, class T2>
void hcDualSet<T1, T2>::clear()
{
    hcSet<T1>::clear();
    otherElements.clear();
}

template <class T1, class T2>
void hcDualSet<T1, T2>::initNULL()
{
    hcSet<T1>::initNULL();
    otherElements.clear();
}

template <class T1, class T2>
void hcDualSet<T1, T2>::init(uint numSlots)
{
    hcSet<T1>::init(numSlots);
    otherElements.assign(numSlots, nullptr);
}

template <class T1, class T2>
void hcDualSet<T1, T2>::expand(uint numNewElements)
{
    // the old code never grew otherElements, so once the base expanded, appendElement wrote past
    // the end of the parallel array
    hcSet<T1>::expand(numNewElements);
    otherElements.resize(this->numMaxSlots, nullptr);
}

template <class T1, class T2>
T2 *hcDualSet<T1, T2>::getOtherObject(const T1 &object) const
{
    const int pos = hcSet<T1>::findElement(object);

    return pos >= 0 ? otherElements[static_cast<uint>(pos)] : nullptr;
}

template <class T1, class T2>
int hcDualSet<T1, T2>::appendElement(T1 &object, T2 &otherObject)
{
    const int pos = hcSet<T1>::appendElement(object);

    if(pos < 0)
    {
        PRINTERR("the set is full and could not be grown");
        return -1;
    }

    otherElements[static_cast<uint>(pos)] = &otherObject;

    return pos;
}

template <class T1, class T2>
int hcDualSet<T1, T2>::removeElement(T1 &object)
{
    // this used to call itself rather than the base: unbounded recursion, reached from
    // hcSet::clear() through the virtual call, so destroying a non-empty one overflowed the stack
    const int pos = hcSet<T1>::removeElement(object);

    if(pos < 0)
        return -1;

    otherElements[static_cast<uint>(pos)] = nullptr;

    return pos;
}

#endif // HCSET_H
