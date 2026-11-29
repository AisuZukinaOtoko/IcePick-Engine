#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

struct NewVertexArrayData;

namespace IcePickRenderer {
	class ShaderProgram;
	struct LinePointVertex3D;
	class VertexArray;

	enum AlphaBlendFunction {
		ONE_MINUS_SRC,
		ADDITIVE
	};

	bool InitRenderer();
	void TerminateRenderer();
	void NewFrame();
	void EndFrame();
	void DrawMesh(VertexArray& vertexArray, ShaderProgram& shaderProgram);
	void DrawMeshNoUniforms(VertexArray& vertexArray, glm::mat4 modelTransformMatrix, ShaderProgram& shaderProgram);
	void UpdateRenderViewProjectionMatrix(const glm::mat4 vpm);

	bool WindowShouldClose();
	void SetWindowTitle(const char* title);
	GLFWwindow* GetRendererWindow();
	void SetCurrentContext(GLFWwindow* window);
	glm::ivec2 GetRendererWindowSize();
	void SetViewportRegion(glm::ivec2 position, glm::ivec2 size);
	bool IsCursorLocked();
	void RequestCursorLock();
	void RequestCursorUnlock();
	glm::vec2 GetMousePos();
	glm::vec2 GetMouseDelta();

	void SetDrawLineShader(const ShaderProgram& lineShaderProgram);
	void DrawLine(const LinePointVertex3D& point1, const LinePointVertex3D& point2);
	void FlushLineRenderBuffer();

	void EnableDepthTesting();
	void DisableDepthTesting();
	void EnableDepthWrites();
	void DisableDepthWrites();
	void EnableBackFaceCulling();
	void DisableBackFaceCulling();
	void EnableAlphaBlending();
	void DisableAlphaBlending();
	void SetAlphaBlendFunction(AlphaBlendFunction blendFunction);
	void FullScreenPass();
	
	// Render camera settings
	//void SetRenderCameraWorldPosition(glm::vec3 CameraWorldPosition);
	//void SetRenderViewProjectionMatrix(glm::mat4 ViewProjectionMatrix);
	//void SetRenderWorldNormalMatrix(glm::mat3 WorldNormalMatrix);
	//NewVertexArrayData AddVertexArray();
}

