#ifndef WCS_APPLICATION_HEADER
#define WCS_APPLICATION_HEADER

#include <memory>

namespace WCS
{

class Application
{
      public:
	Application() = default;
	~Application() = default;

	void initialize();
	void ProgramLoop();
	void Shutdown();

	void Run();

      private:
	bool m_Running = true;
};
} // namespace WCS

extern std::unique_ptr<WCS::Application> Appllciation;

#endif
