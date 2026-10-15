#ifndef HCSINK_H
#define HCSINK_H

/*!	\file
 * 	\brief where hcCore's status and error messages go: the logging sink PRINTMSG and PRINTERR write through
 *
 * 	PRINTMSG and PRINTERR (engine/hcTools.h) used to write to std::cout and std::cerr themselves, which a library
 * 	that runs inside a service cannot have: the service has to decide where a message ends up — a response, a log
 * 	file, nowhere. Now they hand the formatted message to the **current sink**, one per process:
 *
 * 	- With nothing installed, the current sink is the stream sink (hcStreamSink), which writes messages to std::cout
 * 	  and errors to std::cerr, exactly as the macros did. Code and tests that read the streams see no difference.
 * 	- A program installs its own sink with hcSink::install(), or for a scope with hcScopedSink. hcNullSink discards.
 *
 * 	The sink is told the message's verbosity level; PRINTMSG has already dropped messages above VERBOSITY_LEVEL, so
 * 	a sink only filters further if it wants to.
 *
 * 	\par Threads
 * 	Installing is atomic, and current() may be called from any thread. Whether a sink's own message() and error()
 * 	may run concurrently is up to the sink; the stream sink inherits the streams' guarantees.
 *
 * 	\warning A sink must outlive its installation. hcScopedSink makes that hard to get wrong.
 */

#include <string>

using uint = unsigned int;	/*!< \brief the project's spelling of unsigned int (as engine/hcTools.h)				*/

/*!	\brief a destination for status and error messages: the interface PRINTMSG and PRINTERR write through
 *
 * 	Used by address only — installed, never copied — so copying and moving are deleted.
 */
class hcSink{
public:

	hcSink() = default;									/*!< \brief nothing to set up							*/

	hcSink(const hcSink &other)				= delete;	/*!< \brief installed by address, never copied			*/
	hcSink(hcSink &&other)					= delete;	/*!< \brief nor moved									*/
	hcSink &operator=(const hcSink &other)	= delete;	/*!< \brief not copy-assigned							*/
	hcSink &operator=(hcSink &&other)		= delete;	/*!< \brief not move-assigned							*/

	virtual ~hcSink() = default;						/*!< \brief sinks are used through this base			*/

	/*!	\brief receives a status message
	 * 	\param	level	its verbosity level, 0 the most important; PRINTMSG passes only levels within VERBOSITY_LEVEL
	 * 	\param	text	the whole message as genStreamMessage() formatted it, time and source position included,
	 * 					ending in a newline
	 */
	virtual void message(uint level, const std::string &text) = 0;

	/*!	\brief receives an error message
	 * 	\param	text	the whole message as genStreamMessage() formatted it, ending in a newline
	 */
	virtual void error(const std::string &text) = 0;

	/*!	\brief the sink messages go to now
	 * 	\return the installed sink, or the stream sink when none is installed
	 */
	[[nodiscard]] static hcSink &current() noexcept;

	/*!	\brief installs a sink for the whole process
	 * 	\param	sink	the sink, not owned, which must outlive its installation; null goes back to the stream sink
	 * 	\return the sink installed before, or null when none was (the stream sink is the default, not an
	 * 			installation)
	 */
	static hcSink *install(hcSink *sink) noexcept;
};

/*!	\brief the default sink: messages to std::cout, errors to std::cerr, as PRINTMSG and PRINTERR always wrote them	*/
class hcStreamSink final : public hcSink{
public:

	/*!	\brief writes the message to std::cout
	 * 	\param	level	ignored: PRINTMSG has filtered by level already
	 * 	\param	text	the message
	 */
	void message(uint level, const std::string &text) override;

	/*!	\brief writes the message to std::cerr
	 * 	\param	text	the message
	 */
	void error(const std::string &text) override;

	/*!	\brief the one stream sink of the process
	 * 	\return it, created on first use
	 */
	[[nodiscard]] static hcStreamSink &instance() noexcept;
};

/*!	\brief a sink that discards everything — for tests that must not write, and programs that want silence	*/
class hcNullSink final : public hcSink{
public:

	void message(uint /*level*/, const std::string & /*text*/) override {}	/*!< \brief discards the message	*/
	void error(const std::string & /*text*/) override {}					/*!< \brief discards the error		*/
};

/*!	\brief installs a sink for as long as it lives, then restores the one installed before
 *
 * 	\code
 * 	hcNullSink quiet;
 * 	{
 * 	    const hcScopedSink scope(quiet);
 * 	    solve();                          // whatever it reports is discarded
 * 	}                                     // the previous sink is back
 * 	\endcode
 */
class hcScopedSink{
public:

	/*!	\brief installs \p sink
	 * 	\param	sink	the sink; it must outlive this object
	 */
	explicit hcScopedSink(hcSink &sink) noexcept;

	hcScopedSink(const hcScopedSink &other)				= delete;	/*!< \brief one scope, one restore	*/
	hcScopedSink(hcScopedSink &&other)					= delete;	/*!< \brief not moved either		*/
	hcScopedSink &operator=(const hcScopedSink &other)	= delete;	/*!< \brief not copy-assigned		*/
	hcScopedSink &operator=(hcScopedSink &&other)		= delete;	/*!< \brief not move-assigned		*/

	~hcScopedSink();												/*!< \brief restores the previous sink	*/

private:

	hcSink *previous;		/*!< \brief what was installed before, null for the stream sink			*/
};

#endif
