#include <iostream>
#include <fstream>
#include <sstream>
#include "Renderer.h"
#include "VertexArray.h"
#include "VertexBuffer.h"
#include "VertexLayout.h"
#include "RenderLineBuffer.h"
#include "ShaderProgram.h"
#include "Vertex.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "../../src/LogSystem.h"
#include "../Scene Systems/Components.h"
#include "../Utilities/Assert.h"

using namespace IcePick;

void GLAPIENTRY debugCallback(GLenum source, GLenum type, GLuint id,
	GLenum severity, GLsizei length,
	const GLchar* message, const void* userParam) {
	IP_LOG(message, IP_ERROR_LOG);
}

static void OnWindowResize(GLFWwindow* window, int width, int height) {
	IcePickRenderer::SetViewportRegion({ 0, 0 }, { width, height });
}

namespace IcePickRenderer {
	static GLFWwindow* MainTargetWindow = nullptr;
	static glm::ivec2 MainTargetWindowSize;
	static glm::vec2 CurrentFrameMousePosition;
	static glm::vec2 MouseDelta;
	static glm::vec3 CameraPosition;
	static glm::mat4 RenderViewProjectionMatrix;
	static glm::mat3 RenderWorldNormalMatrix; // No translation
	static std::vector<VertexArray> VertexArrays;

	static unsigned int InternalEmptyVertexArrayId = 0;
	static unsigned int InternalLineVertexArrayId = 0;
	static unsigned int InternalLineBufferId = 0;
	static RenderLineBuffer LineBuffer;
	static ShaderProgram LineShaderProgram;

	bool InitRenderer() {
		if (!glfwInit())
			return false;

		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
		glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);


		MainTargetWindow = glfwCreateWindow(1280, 960, "IcePick Engine", NULL, NULL);
		if (!MainTargetWindow)
			return false;

		glfwMakeContextCurrent(MainTargetWindow);
		glfwSwapInterval(0);
		glfwMaximizeWindow(MainTargetWindow);
		glfwGetWindowSize(MainTargetWindow, &MainTargetWindowSize[0], &MainTargetWindowSize[1]);
		IP_ASSERT((MainTargetWindowSize[0] != 0 && MainTargetWindowSize[1] != 0), "Invalid window size");
		glViewport(0, 0, MainTargetWindowSize[0], MainTargetWindowSize[1]);
		glfwSetFramebufferSizeCallback(MainTargetWindow, OnWindowResize);

		// Init glew
		glewExperimental = GL_TRUE;
		GLenum err = glewInit();
		if (GLEW_OK != err) {
			fprintf(stderr, "Error: %s\n", glewGetErrorString(err));
			return false;
		}

		std::cout << "Vendor:   " << glGetString(GL_VENDOR) << '\n';
		std::cout << "Renderer: " << glGetString(GL_RENDERER) << '\n';
		std::cout << "Version:  " << glGetString(GL_VERSION) << '\n';
		std::cout << "OpenGL shading language version: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << '\n';

		IP_ASSERT(GL_ARB_buffer_storage, "Buffer storage not supported.");

		EnableAlphaBlending();
		SetAlphaBlendFunction(ONE_MINUS_SRC);

		EnableDepthTesting();
		//glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LESS);
		glEnable(GL_CULL_FACE);
		glCullFace(GL_BACK);

		// Line Rendering Setup
		glGenVertexArrays(1, &InternalLineVertexArrayId);
		glBindVertexArray(InternalLineVertexArrayId);

		glGenBuffers(1, &InternalLineBufferId);
		glBindBuffer(GL_ARRAY_BUFFER, InternalLineBufferId);
		glBufferData(GL_ARRAY_BUFFER, LineBuffer.MaxLinePointCount * sizeof(LinePointVertex3D), nullptr, GL_DYNAMIC_DRAW);

		const VertexLayout& layout = LinePointVertex3D::GetVertexLayout();
		const auto& elements = layout.GetElements();
		for (unsigned int i = 0; i < elements.size(); i++) {
			const IcePickRenderer::VertexBufferElement& element = elements[i];
			glEnableVertexAttribArray(i);
			glVertexAttribPointer(i, element.count, element.type, element.normalized, layout.GetStride(), (const void*)element.offset);
		}

		// Full Screen Pass setup
		glGenVertexArrays(1, &InternalEmptyVertexArrayId);

		glBindVertexArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, 0);

		// OpenGL Debug Callbacks
		glDebugMessageCallback(debugCallback, nullptr);
		glDebugMessageControl(GL_DONT_CARE, GL_DEBUG_TYPE_ERROR, GL_DEBUG_SEVERITY_HIGH, 0, nullptr, GL_TRUE);
		glDebugMessageControl(GL_DONT_CARE,	GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);


		VertexArrays.reserve(100);
		return true;
	}

	void NewFrame() {
		double x, y;
		glfwGetCursorPos(MainTargetWindow, &x, &y);
		MouseDelta = glm::vec2(x, y) - CurrentFrameMousePosition;
		CurrentFrameMousePosition = glm::vec2(x, y);

		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		//glClearColor(0.6f, 0.8f, 1.0f, 1.0f);
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	}

	void EndFrame()	{
		glfwSwapBuffers(MainTargetWindow);
	}

	void UpdateRenderViewProjectionMatrix(const glm::mat4 vpm) {
		RenderViewProjectionMatrix = vpm;
	}

	bool WindowShouldClose() {
		return glfwWindowShouldClose(MainTargetWindow);
	}

	void SetWindowTitle(const char* title) {
		glfwSetWindowTitle(MainTargetWindow, title);
	}

	GLFWwindow* GetRendererWindow()	{
		return MainTargetWindow;
	}

	void SetCurrentContext(GLFWwindow* window) {
		glfwMakeContextCurrent(window);
	}

	glm::ivec2 GetRendererWindowSize() {
		return MainTargetWindowSize;
	}

	void SetViewportRegion(glm::ivec2 position, glm::ivec2 size) {
		glViewport(position.x, position.y, size.x, size.y);
	}

	bool IsCursorLocked() {
		return (glfwGetInputMode(MainTargetWindow, GLFW_CURSOR) == GLFW_CURSOR_DISABLED);
	}

	void RequestCursorLock() {
		glfwSetInputMode(MainTargetWindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
	}

	void RequestCursorUnlock() {
		glfwSetInputMode(MainTargetWindow, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
	}

	glm::vec2 GetMousePos() {
		return CurrentFrameMousePosition;
	}

	glm::vec2 GetMouseDelta() {
		return MouseDelta;
	}

	void SetDrawLineShader(const ShaderProgram& lineShaderProgram) {
		LineShaderProgram = lineShaderProgram;
	}

	void DrawLine(const LinePointVertex3D& point1, const LinePointVertex3D& point2) {
		if (LineBuffer.NumPoints + 2 > LineBuffer.MaxLinePointCount) {
			FlushLineRenderBuffer();
		}

		LineBuffer.LinePoints[LineBuffer.NumPoints] = point1;
		LineBuffer.NumPoints++;
		LineBuffer.LinePoints[LineBuffer.NumPoints] = point2;
		LineBuffer.NumPoints++;
	}

	void FlushLineRenderBuffer() {
		if (LineBuffer.NumPoints == 0)
			return;

		//LineShaderProgram.SetUniformMat4("u_ViewProjectionMatrix", RenderViewProjectionMatrix);
		LineShaderProgram.Use();

		glBindVertexArray(InternalLineVertexArrayId);
		glBindBuffer(GL_ARRAY_BUFFER, InternalLineBufferId);
		glBufferSubData(GL_ARRAY_BUFFER, 0,	LineBuffer.NumPoints * sizeof(LinePointVertex3D), LineBuffer.LinePoints);
		glDrawArrays(GL_LINES, 0, LineBuffer.NumPoints);

		LineShaderProgram.UnBind();
		LineBuffer.NumPoints = 0;
	}

	void EnableDepthTesting() {
		glEnable(GL_DEPTH_TEST);
	}

	void DisableDepthTesting() {
		glDisable(GL_DEPTH_TEST);
	}

	void EnableDepthWrites() {
		glDepthMask(GL_TRUE);
	}

	void DisableDepthWrites() {
		glDepthMask(GL_FALSE);
	}

	void EnableBackFaceCulling() {
		glEnable(GL_CULL_FACE);
	}

	void DisableBackFaceCulling() {
		glDisable(GL_CULL_FACE);
	}

	void EnableAlphaBlending() {
		glEnable(GL_BLEND);
	}

	void DisableAlphaBlending() {
		glDisable(GL_BLEND);
	}

	void SetAlphaBlendFunction(AlphaBlendFunction blendFunction) {
		switch (blendFunction) {
		case ONE_MINUS_SRC:
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			break;
		case ADDITIVE:
			glBlendFunc(GL_ONE, GL_ONE);
			break;
		default:
			break;
		}
	}

	void FullScreenPass() {
		glBindVertexArray(InternalEmptyVertexArrayId);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	//void SetRenderCameraWorldPosition(glm::vec3 CameraWorldPosition) {
	//	CameraPosition = CameraWorldPosition;
	//}

	//void SetRenderViewProjectionMatrix(glm::mat4 ViewProjectionMatrix) {
	//	RenderViewProjectionMatrix = ViewProjectionMatrix;
	//}

	//void SetRenderWorldNormalMatrix(glm::mat3 WorldNormalMatrix) {
	//	RenderWorldNormalMatrix = WorldNormalMatrix;
	//}

	void DrawMesh(IcePickRenderer::VertexArray& vertexArray, IcePickRenderer::ShaderProgram& shaderProgram) {
		shaderProgram.Use();
		vertexArray.Bind();
		glDrawElements(GL_TRIANGLES, vertexArray.IndexCount, GL_UNSIGNED_INT, nullptr);
		vertexArray.Unbind();
		shaderProgram.UnBind();
	}

	void DrawMeshNoUniforms(IcePickRenderer::VertexArray& vertexArray, glm::mat4 modelTransformMatrix, IcePickRenderer::ShaderProgram& shaderProgram) {
		shaderProgram.Use();
		vertexArray.Bind();
		glDrawElements(GL_TRIANGLES, vertexArray.IndexCount, GL_UNSIGNED_INT, nullptr);
		vertexArray.Unbind();
		shaderProgram.UnBind();
	}

	void TerminateRenderer() {
		for (VertexArray& va : VertexArrays) {
			va.Destroy();
		}
		VertexArrays.clear();

		glDeleteBuffers(1, &InternalLineBufferId);
		glDeleteVertexArrays(1, &InternalLineVertexArrayId);
		glDeleteVertexArrays(1, &InternalEmptyVertexArrayId);
	}
}
