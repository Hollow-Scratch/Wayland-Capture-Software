#include "Application.hpp"

namespace WCS
{

void Application::initialize()
{
}

void Application::ProgramLoop()
{
}

void Application::Shutdown()
{
}

void Application::Run()
{
	Application::initialize();

	while (m_Running) {

		Application::ProgramLoop();
	}

	Application::Shutdown();
}
} // namespace WCS
