#ifndef HCSORTEDLIST_H
#define HCSORTEDLIST_H

#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using uint = unsigned int;	/*!< \brief the project's spelling of unsigned int					*/

/*!	\file
 * 	\brief the ordered pointer lists: hcSortedList and hcSortedListStorage
 *
 * 	A list of non-owning `T*` kept in ascending order of `*T`, and an owning variant of it. Unlike
 * 	hcSet these have no slots and no holes: positions shift when an element is inserted or removed,
 * 	so a position is only valid until the next change. Elements are compared *by value* for ordering
 * 	and *by address* for lookup and removal, which is what lets the same value appear more than once.
 *
 * 	This header deliberately depends on nothing but the standard library.
 */

//------------------------------------------------------------------------------------------------------------
//
//                          hcSortedList<T>
//
//------------------------------------------------------------------------------------------------------------

template<class T>
class hcSortedListStorage;

/*!	\brief a list of non-owning pointers held in ascending order of the objects they point at
 *
 * 	**What it is.** insertElement() puts an object where `operator<` says it belongs and returns that
 * 	position. Positions are *not* stable: inserting or removing shifts everything after the change,
 * 	so an index must be used before the next modification. `T` needs `operator<` and `operator>`.
 *
 * 	**Ownership.** hcSortedList owns nothing; the objects must outlive it. hcSortedListStorage is the
 * 	owning variant, with the same interface.
 *
 * 	**Identity versus order.** Ordering compares the objects, lookup compares addresses: two objects
 * 	of equal value are two entries, and removeElement() removes the one you pass, not an equal one.
 *
 * 	**Layout.** #elements holds #numMaxSlots entries of which the first #numElements are live and the
 * 	rest are nullptr. Walking it is a plain loop to #numElements.
 *
 * 	**Threads.** None of this is synchronised.
 */
template <class T>
class hcSortedList{
public:

    uint numElements	= 0;	/*!< \brief how many elements are in the list, at the front of #elements	*/
    uint numMaxSlots	= 0;	/*!< \brief how many entries #elements has before it has to grow			*/
    std::vector<T*> elements;	/*!< \brief the elements in ascending order, then nullptr to the end		*/

    /*!	\brief an empty list with room for a given number of elements
     * 	\param	numSlots		how many to make room for; it grows as needed
     */
    explicit hcSortedList(uint numSlots = 128);

    /*!	\brief copies the list, sharing the objects; hcSortedList owns nothing
     * 	\param	other			the list to copy
     */
    hcSortedList(const hcSortedList<T> &other) = default;

    /*!	\brief takes over another list's entries
     * 	\param	other			the list to move from, left empty
     */
    hcSortedList(hcSortedList<T> &&other) noexcept;

    virtual ~hcSortedList() = default;
    	/*!< \brief destroys nothing it holds														*/

    /*!	\brief copies the list, sharing the objects
     * 	\param	other			the list to copy
     * 	\return this list
     */
    hcSortedList<T> &operator=(const hcSortedList<T> &other) = default;

    /*!	\brief takes over another list's entries
     * 	\param	other			the list to move from, left empty
     * 	\return this list
     */
    hcSortedList<T> &operator=(hcSortedList<T> &&other) noexcept;

    /*!	\brief points this list at an owning list's elements without taking ownership
     * 	\param	other			the owning list whose elements to refer to
     * 	\return this list
     * 	\warning The objects stay owned by `other`; this list must not outlive it.
     */
    hcSortedList<T> &operator=(const hcSortedListStorage<T> &other);

    /*!	\brief the element at a position
     * 	\param	n				the position, 0 to numElements-1
     * 	\return the element there
     * 	\throw	std::out_of_range if the position is past the end
     */
    T &operator[](uint n) const;

    void clear();
    	/*!< \brief removes every element and releases the entries, leaving the list empty			*/

    void initNULL();
    	/*!< \brief resets the counters and drops the entries without removing elements first		*/

    /*!	\brief discards the contents and starts again with a given number of entries
     * 	\param	numSlots		how many entries to allocate
     */
    void init(uint numSlots = 1024);

    /*!	\brief adds entries at the end
     * 	\param	numNewElements	how many to add; 0 is treated as 1024
     */
    virtual void expand(uint numNewElements);

    /*!	\brief the position of an object, compared by address
     * 	\param	object			the object to look for
     * 	\return its position, or -1 if this list does not hold it
     */
    [[nodiscard]] virtual int findElement(const T &object) const;

    /*!	\brief whether this list holds an object, compared by address
     * 	\param	object			the object to look for
     * 	\return whether it is here
     */
    [[nodiscard]] virtual bool hasElement(const T &object) const;

    /*!	\brief inserts an object where its value belongs
     * 	\param	object			the object; the list stores its address and does not copy it
     * 	\return the position it went to; everything at or after it moved up by one
     */
    uint insertElement(T &object);

    /*!	\brief takes an object out, closing the gap
     * 	\param	object			the object to remove, found by address
     * 	\return the position it was at, or -1 if this list did not hold it
     */
    virtual int removeElement(T &object);

    /*!	\brief restores ascending order after the elements changed value underneath the list
     * 	\return whether anything had to move
     */
    bool sort();

    void dump() const;
    	/*!< \brief writes the element count to stdout, for debugging								*/
};

template <class T>
hcSortedList<T>::hcSortedList(uint numSlots)
{
    init(numSlots);
}

template <class T>
hcSortedList<T> &hcSortedList<T>::operator=(const hcSortedListStorage<T> &other)
{
    // the old body looped to numElements straight after init() had zeroed it, so it copied nothing
    init(other.numMaxSlots);

    numElements = other.numElements;
    for(uint i=0; i<numElements; ++i)
        elements[i] = other.elements[i];

    return *this;
}

template <class T>
T &hcSortedList<T>::operator[](uint n) const
{
    // this used to print to stdout and call exit(1), ending the process from inside a container
    if(n >= numElements)
        throw std::out_of_range("hcSortedList::operator[]: position " + std::to_string(n)
        		+ " is past the end (" + std::to_string(numElements) + " elements)");

    return *elements[n];
}

template <class T>
void hcSortedList<T>::clear()
{
    while(numElements > 0)
        removeElement(*elements[0]);		// virtual: the owning variant destroys, this one forgets

    initNULL();
}

// the counts go with the entries: a defaulted move took the vector and copied the counts, and the moved-from list
// went on claiming the elements - its destructor indexed its empty vector (SL1, refactor/BUGS.md)
template <class T>
hcSortedList<T>::hcSortedList(hcSortedList<T> &&other) noexcept :
    numElements(std::exchange(other.numElements, 0)),
    numMaxSlots(std::exchange(other.numMaxSlots, 0)),
    elements(std::move(other.elements))
{
    other.elements.clear();						// moved from: valid, unspecified - empty, as its counts say
}

template <class T>
hcSortedList<T> &hcSortedList<T>::operator=(hcSortedList<T> &&other) noexcept
{
    if(this == &other)
        return *this;

    numElements	= std::exchange(other.numElements, 0);
    numMaxSlots	= std::exchange(other.numMaxSlots, 0);
    elements	= std::move(other.elements);
    other.elements.clear();
    return *this;
}

template <class T>
void hcSortedList<T>::initNULL()
{
    numElements	= 0;
    numMaxSlots	= 0;

    elements.clear();
}

template <class T>
void hcSortedList<T>::init(uint numSlots)
{
    clear();

    elements.assign(numSlots, nullptr);

    numMaxSlots	= numSlots;
    numElements	= 0;
}

template <class T>
void hcSortedList<T>::expand(uint numNewElements)
{
    if(numNewElements == 0)
        numNewElements = 1024;

    numMaxSlots += numNewElements;
    elements.resize(numMaxSlots, nullptr);
}

template <class T>
int hcSortedList<T>::findElement(const T &object) const
{
    for(uint i=0; i<numElements; ++i)
        if(elements[i] == &object)
            return static_cast<int>(i);

    return -1;
}

template <class T>
bool hcSortedList<T>::hasElement(const T &object) const
{
    return findElement(object) > -1;
}

template <class T>
uint hcSortedList<T>::insertElement(T &object)
{
    if(numElements == numMaxSlots)
        expand(numMaxSlots);

    // the binary search for the insertion point, kept as it was: it decides the position, and the
    // order it produces for equal values is what the callers' data already depends on
    uint l = 0;
    uint m = numElements / 2;
    uint h = numElements > 0 ? numElements - 1 : 0;

    while(true)
    {
        if(numElements == 0)												break;
        if(object <= *elements[m] && (m==0 || object >= *elements[m-1]))	break;

        if(object > *elements[m])
        {
            if(m==h-1 || m==h)
            {
                m = object > *elements[h] ? h+1 : h;
                break;
            }
            l = m;
            m = (h-m)/2+l;
        }
        else
        {
            if(m==l) break;
            h = m;
            m = (m-l)/2+l;
        }
    }

    // the old code allocated a whole new array on every single insert; shifting in place does not
    for(uint j=numElements; j>m; --j)
        elements[j] = elements[j-1];

    elements[m] = &object;
    ++numElements;

    return m;
}

template <class T>
int hcSortedList<T>::removeElement(T &object)
{
    const int pos = findElement(object);

    if(pos < 0)
        return -1;

    for(uint i=static_cast<uint>(pos)+1; i<numElements; ++i)
        elements[i-1] = elements[i];

    elements[numElements-1] = nullptr;
    --numElements;

    return pos;
}

template <class T>
bool hcSortedList<T>::sort()
{
    const auto byValue	= [](const T *a, const T *b){ return *a < *b; };
    const auto first	= elements.begin();
    const auto last		= first + numElements;

    if(std::is_sorted(first, last, byValue))
        return false;

    // stable, as the bubble sort this replaces was: it only swapped on a strict greater-than
    std::stable_sort(first, last, byValue);

    return true;
}

template <class T>
void hcSortedList<T>::dump() const
{
    printf("--- hcSortedList: %u of %u entries used\n", numElements, numMaxSlots);
}

//------------------------------------------------------------------------------------------------------------
//
//                          hcSortedListStorage<T>
//
//------------------------------------------------------------------------------------------------------------

/*!	\brief an hcSortedList that owns what it holds
 *
 * 	Same ordering and the same interface, but removeElement() destroys the element, the destructor
 * 	destroys whatever is left, and copying deep-copies through `T`'s copy constructor.
 * 	extractElement() hands one element back without destroying it.
 *
 * 	\warning Assigning one of these through an `hcSortedList<T>&` uses the base's assignment, which
 * 			 copies the pointers without copying the objects — and then two owners free the same
 * 			 memory. The base assignment is not virtual, so the compiler cannot prevent it.
 */
template <class T>
class hcSortedListStorage : public hcSortedList<T>{
public:

    /*!	\brief an empty owning list with room for a given number of elements
     * 	\param	numSlots		how many to make room for
     */
    explicit hcSortedListStorage(uint numSlots = 128);

    /*!	\brief copies every element through T's copy constructor
     * 	\param	other			the list to copy
     */
    hcSortedListStorage(const hcSortedListStorage<T> &other);

    /*!	\brief takes over another list's elements
     * 	\param	other			the list to move from, left empty
     */
    hcSortedListStorage(hcSortedListStorage<T> &&other) noexcept = default;

    ~hcSortedListStorage() override;
    	/*!< \brief destroys everything still held													*/

    /*!	\brief copies every element through T's copy constructor
     * 	\param	other			the list to copy
     * 	\return this list
     */
    hcSortedListStorage<T> &operator=(const hcSortedListStorage<T> &other);

    /*!	\brief takes over another list's elements
     * 	\param	other			the list to move from, left empty
     * 	\return this list
     */
    hcSortedListStorage<T> &operator=(hcSortedListStorage<T> &&other) noexcept;

    /*!	\brief takes an element out and destroys it
     * 	\param	object			the element to remove, found by address
     * 	\return the position it was at, or -1 if this list did not hold it
     */
    int removeElement(T &object) override;

    /*!	\brief takes an element out without destroying it, handing ownership to the caller
     * 	\param	object			the element to extract, found by address
     * 	\return whether it was here; the caller must delete it afterwards
     */
    bool extractElement(T &object);
};

template <class T>
hcSortedListStorage<T>::hcSortedListStorage(uint numSlots) : hcSortedList<T>(numSlots){}

template <class T>
hcSortedListStorage<T>::hcSortedListStorage(const hcSortedListStorage<T> &other)
	: hcSortedList<T>(other.numMaxSlots)
{
    *this = other;
}

template <class T>
hcSortedListStorage<T>::~hcSortedListStorage()
{
    this->clear();
}

template <class T>
hcSortedListStorage<T> &hcSortedListStorage<T>::operator=(hcSortedListStorage<T> &&other) noexcept
{
    if(this == &other)
        return *this;

    this->clear();									// what it owned goes first: a defaulted move leaked it
    // as the base, explicitly: the base's operator=(const hcSortedListStorage &) - share without owning - would
    // match the storage exactly, and both lists would delete the elements
    hcSortedList<T>::operator=(static_cast<hcSortedList<T> &&>(other));
    return *this;
}

template <class T>
hcSortedListStorage<T> &hcSortedListStorage<T>::operator=(const hcSortedListStorage<T> &other)
{
    if(this == &other)
        return *this;

    this->init(other.numMaxSlots);
    this->numElements = other.numElements;

    for(uint i=0; i<this->numElements; ++i)
        this->elements[i] = new T(*other.elements[i]);

    return *this;
}

template <class T>
int hcSortedListStorage<T>::removeElement(T &object)
{
    // the old body decremented numElements and nulled the last entry even when nothing matched,
    // so removing a non-member silently dropped the last element — and underflowed on an empty list
    const int pos = hcSortedList<T>::removeElement(object);

    if(pos >= 0)
        delete &object;

    return pos;
}

template <class T>
bool hcSortedListStorage<T>::extractElement(T &object)
{
    return hcSortedList<T>::removeElement(object) >= 0;
}

#endif // HCSORTEDLIST_H
