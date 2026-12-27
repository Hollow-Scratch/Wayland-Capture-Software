#ifndef WCS_APPLICATION_HEADER
#define WCS_APPLICATION_HEADER

#include <memory>
#include <string>
#include <systemd/sd-bus-protocol.h>
#include <systemd/sd-bus.h>
namespace WCS
{

class Application
{
      public:
	Application() = default;
	~Application() = default;

	void Run();

      private:
	using BusPtr = std::unique_ptr<sd_bus, decltype(&sd_bus_flush_close_unref)>;
	BusPtr m_Bus{nullptr, sd_bus_flush_close_unref};

	using SlotPtr = std::unique_ptr<sd_bus_slot, decltype(&sd_bus_slot_unref)>;
	using MessagePtr = std::unique_ptr<sd_bus_message, decltype(&sd_bus_message_unref)>;

	std::string m_Sender;
	std::string m_Session;
	uint32_t m_Node = 0;

	MessagePtr Request(const char *method);
	void CreateSession();
	void SelectSources();
	void Start();
	int OpenPipeWireRemote();
	void initialize();
	void ProgramLoop();
};
} // namespace WCS

#endif
