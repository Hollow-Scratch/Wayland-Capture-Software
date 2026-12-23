#ifndef WCS_APPLICATION_HEADER
#define WCS_APPLICATION_HEADER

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

#endif
