#include "../Render Systems/Renderer.h"
#include "EngineLayer.h"
#include "../LogSystem.h"
#include "EngineAPI.h"
#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>
#include "../Utilities/DebugStatistics.h"
#include "../Scene Systems/Components.h"
#include "../Scene Systems/SceneCamera.h"
#include "../Event Systems/EventHandler.h"

#include "../Scene Systems/AssetRegistry.h"
#include "../Physics Systems/PhysicsUtils.h"
#include <cstddef>


IcePick::Input IcePick::EngineLayer::GameInput;

static IcePick::UUID BloomThresholdShaderId{ IcePick::UUID::Unitialised() };
static IcePick::UUID BloomUpscaleShaderId{ IcePick::UUID::Unitialised() };
static IcePick::UUID BloomDownscaleShaderId{ IcePick::UUID::Unitialised() };
static IcePick::UUID BloomApplyShaderId{ IcePick::UUID::Unitialised() };

static IcePick::UUID ToneMapperMaterialInstanceId{ IcePick::UUID::Unitialised() };
static IcePick::UUID FrameBufferCopyMaterialInstanceId{ IcePick::UUID::Unitialised() };


namespace IcePick {
	struct DrawCommand {
		glm::mat4 ModelMatrix = glm::mat4(1.0f);
		glm::mat3 NormalMatrix = glm::mat3(1.0f);
		UUID MaterialInstanceId = UUID::Unitialised();
		unsigned int VertexArrayId = 0;
	};
}
static std::vector<IcePick::DrawCommand> NonOpaqueDrawCommandQueue;

namespace IcePick {

	void EngineLayer::OnAttach() {
		// Verify UBO layout offsets
		m_SceneRenderDetailsUniformBuffer.Init();
		static_assert(offsetof(SceneRenderDetails, ViewProjectionMatrix) == 0);
		static_assert(offsetof(SceneRenderDetails, CameraPosition) == 64);
		static_assert(offsetof(SceneRenderDetails, SunDirection) == 80);
		static_assert(offsetof(SceneRenderDetails, SunColour) == 96);
		static_assert(offsetof(SceneRenderDetails, AmbientLightColour) == 112);
		static_assert(offsetof(SceneRenderDetails, AccumulatedTime) == 132);
		static_assert(sizeof(SceneRenderDetails) == 144);

		glm::ivec2 windowSize = IcePickRenderer::GetRendererWindowSize();
		IcePickRenderer::TextureSettings colourTextureSettings{ windowSize.x, windowSize.y, IcePickRenderer::TextureSettings::TextureFormat::RGBA16F };
		IcePickRenderer::TextureSettings debugTextureSettings{ windowSize.x, windowSize.y, IcePickRenderer::TextureSettings::TextureFormat::RG32UI };
		IcePickRenderer::TextureSettings depthStencilTextureSettings{ windowSize.x, windowSize.y, IcePickRenderer::TextureSettings::TextureFormat::DEPTH_STENCIL_TEXTURE };

		IcePickRenderer::Texture colourTextureOne{ colourTextureSettings };
		IcePickRenderer::Texture colourTextureTwo{ colourTextureSettings };
		IcePickRenderer::Texture debugTexture{ debugTextureSettings };
		IcePickRenderer::Texture depthStencilTexture{ depthStencilTextureSettings };

		//m_RenderTextureStorage.reserve(0);
		m_RenderTextureStorage.push_back(colourTextureOne);
		m_RenderTextureStorage.push_back(colourTextureTwo);
		m_RenderTextureStorage.push_back(debugTexture);
		m_RenderTextureStorage.push_back(depthStencilTexture);

		const unsigned int numTexturesPerFrameBuffer = 2;
		IcePickRenderer::Texture frameBufferOneTextures[numTexturesPerFrameBuffer] = { colourTextureOne, debugTexture };
		IcePickRenderer::Texture frameBufferTwoTextures[numTexturesPerFrameBuffer] = { colourTextureTwo, debugTexture };

		bool transferTextureOwnership = false;
		m_FrameBufferOne.InitWithTargets(frameBufferOneTextures, numTexturesPerFrameBuffer, depthStencilTexture, transferTextureOwnership);
		m_FrameBufferTwo.InitWithTargets(frameBufferTwoTextures, numTexturesPerFrameBuffer, depthStencilTexture, transferTextureOwnership);

		AssetRegistry& assetRegistry = GetAssetRegistry();
		IP_ASSERT(assetRegistry.IsInitialised(), "Asset Registry must be initialised before attaching the engine layer.");

		m_ScriptRunner.Init(m_AssetLoader, m_PhysicsSystem3D, m_SceneCamera);
		m_AssetLoader.Init();
		m_PhysicsSystem3D.Init();

		EngineAPI engineAPI{ shared_from_this() };
		IcePickRenderer::ShaderSource shaderSource;
		shaderSource.VertexShaderSource = engineAPI.LoadShaderSourceFile("Game Engine/res/Shaders/fullScreenPass.vert.shader");

		// Bloom material setup
		m_RenderMipChain.Init(windowSize.x, windowSize.y);
		shaderSource.FragmentShaderSource = engineAPI.LoadShaderSourceFile("Game Engine/res/Shaders/bloomUpscaling.frag.shader");
		BloomUpscaleShaderId = engineAPI.CreateShaderFromSource(shaderSource);

		shaderSource.FragmentShaderSource = engineAPI.LoadShaderSourceFile("Game Engine/res/Shaders/bloomThreshold.frag.shader");
		BloomThresholdShaderId = engineAPI.CreateShaderFromSource(shaderSource);

		shaderSource.FragmentShaderSource = engineAPI.LoadShaderSourceFile("Game Engine/res/Shaders/bloomDownscaling.frag.shader");
		BloomDownscaleShaderId = engineAPI.CreateShaderFromSource(shaderSource);
		
		shaderSource.FragmentShaderSource = engineAPI.LoadShaderSourceFile("Game Engine/res/Shaders/bloomApply.frag.shader");
		BloomApplyShaderId = engineAPI.CreateShaderFromSource(shaderSource);
		//MaterialBase bloomUpscaleMaterialBase;
		//bloomUpscaleMaterialBase.ShaderId = bloomUpscaleShaderId;
		//MaterialBaseReadRenderTexture materialBaseMipTextureData{ MaterialBaseReadRenderTexture::RenderTextureType::MIP_CHAIN };
		//bloomUpscaleMaterialBase.MaterialReadRenderTextures.push_back(materialBaseMipTextureData);
		//bloomUpscaleMaterialBase.WriteDepthTexture = false;

		//MaterialInstance bloomUpscaleMaterialInstance = bloomUpscaleMaterialBase.CreateEmptyInstanceFromBase();

		//engineAPI.RegisterMaterialBase(bloomUpscaleMaterialBase);
		//BloomUpscaleMaterialInstanceId = engineAPI.RegisterMaterialInstance(bloomUpscaleMaterialInstance);

		// Tone mapping material setup
		shaderSource.FragmentShaderSource = engineAPI.LoadShaderSourceFile("Game Engine/res/Shaders/pbrNeutralToneMapper.frag.shader");
		UUID toneMapperShaderId = engineAPI.CreateShaderFromSource(shaderSource);

		MaterialBase toneMapperMaterialBase;
		toneMapperMaterialBase.ShaderId = toneMapperShaderId;
		MaterialBaseReadRenderTexture materialBaseSceneTextureData{ MaterialBaseReadRenderTexture::RenderTextureType::COLOUR };
		toneMapperMaterialBase.MaterialReadRenderTextures.push_back(materialBaseSceneTextureData);
		toneMapperMaterialBase.WriteDepthTexture = false;

		MaterialInstance toneMapperMaterialInstance = toneMapperMaterialBase.CreateEmptyInstanceFromBase();

		engineAPI.RegisterMaterialBase(toneMapperMaterialBase);
		ToneMapperMaterialInstanceId = engineAPI.RegisterMaterialInstance(toneMapperMaterialInstance);

		// Copy buffer shader setup
		shaderSource.FragmentShaderSource = engineAPI.LoadShaderSourceFile("Game Engine/res/Shaders/copyFrameTexture.frag.shader");
		UUID copyBufferShaderId = engineAPI.CreateShaderFromSource(shaderSource);

		MaterialBase copyBufferMaterialBase;
		copyBufferMaterialBase.ShaderId = copyBufferShaderId;
		MaterialBaseReadRenderTexture materialBaseActiveTextureData{ MaterialBaseReadRenderTexture::RenderTextureType::ACTIVE_COLOUR };
		copyBufferMaterialBase.MaterialReadRenderTextures.push_back(materialBaseActiveTextureData);
		copyBufferMaterialBase.WriteDepthTexture = false;

		MaterialInstance copyBufferMaterialInstance = copyBufferMaterialBase.CreateEmptyInstanceFromBase();
		engineAPI.RegisterMaterialBase(copyBufferMaterialBase);
		FrameBufferCopyMaterialInstanceId = engineAPI.RegisterMaterialInstance(copyBufferMaterialInstance);

		// Terrain System
		m_TerrainSystem.Init(m_AssetLoader.GetShaderLoader(), m_AssetLoader.GetMaterialLoader());

		// Scene setup
		m_CurrentScene.Init();
		m_SceneRenderDetails.SunDirection = glm::normalize(glm::vec3(-2.0f, -3.0f, -4.0f));
	}

	void EngineLayer::OnUpdate(DeltaTime dt) {
		m_SceneRenderDetails.AccumulatedTime += dt.GetDelta();

		auto& activeSceneRegistry = GetActiveSceneRegistry();

		auto animatedMeshesView = activeSceneRegistry.view<AnimatorComponent, MeshRendererComponent>();
		for (entt::entity entity : animatedMeshesView) {
			MeshRendererComponent& meshRendererComponent = activeSceneRegistry.get<MeshRendererComponent>(entity);
			AnimatorComponent& animatorComponent = activeSceneRegistry.get<AnimatorComponent>(entity);

			if (meshRendererComponent.MeshType == ImportSettings::MeshType::SKELETAL_MESH) {
				IcePickRenderer::SkinnedMeshData& skinnedMeshData = m_AssetLoader.GetSkinnedMeshData(meshRendererComponent);
				Skeleton& meshSkeleton = m_AssetLoader.GetSkeletonById(skinnedMeshData.SkeletonId);
				if (m_CurrentRuntimeState == RuntimeState::RUNNING) {
					m_Animator.ProcessAnimationClip(meshSkeleton, animatorComponent, m_AssetLoader.GetAnimationLoader(), dt);
				}
				m_Animator.CalculateSkeletonTransforms(meshSkeleton);
			}
		}

		if (m_CurrentRuntimeState == RuntimeState::RUNNING) {
			auto scriptedEntitiesView = activeSceneRegistry.view<ScriptComponent>();
			for (entt::entity entity : scriptedEntitiesView) {
				ScriptComponent& entityScriptComponent = activeSceneRegistry.get<ScriptComponent>(entity);

				for (auto& scriptSlot : entityScriptComponent.ScriptSlots) {
					if (!scriptSlot.Active && scriptSlot.ScriptId != UUID::Unitialised()) //TODO verify conditional logic
						continue;

					Script& entityScript = m_ScriptRunner.GetScriptById(scriptSlot.ScriptId);

					if (!entityScript.IsValid)
						continue;

					sol::protected_function_result result = entityScript.OnUpdateFunction(entityScriptComponent.Self, dt.GetDelta());
					if (!result.valid()) {
						sol::error err = result;
						IP_LOG(err.what(), IP_ERROR_LOG);
						scriptSlot.Active = false;
					}
				}				
			}
		}		

		auto ikSolversView = activeSceneRegistry.view<IKSolverComponent, MeshRendererComponent>();
		for (entt::entity entity : ikSolversView) {
			TransformComponent& entityTransformComponent = activeSceneRegistry.get<TransformComponent>(entity);
			MeshRendererComponent& meshRendererComponent = activeSceneRegistry.get<MeshRendererComponent>(entity);
			IKSolverComponent& ikSolverComponent = activeSceneRegistry.get<IKSolverComponent>(entity);

			glm::mat4 entityTransformMatrix = glm::translate(glm::mat4(1.0f), entityTransformComponent.Position);
			entityTransformMatrix *= glm::toMat4(entityTransformComponent.Rotation);
			entityTransformMatrix = glm::scale(entityTransformMatrix, entityTransformComponent.Scale);

			if (meshRendererComponent.MeshType == ImportSettings::MeshType::SKELETAL_MESH) {
				IcePickRenderer::SkinnedMeshData& skinnedMeshData = m_AssetLoader.GetSkinnedMeshData(meshRendererComponent);
				Skeleton& meshSkeleton = m_AssetLoader.GetSkeletonById(skinnedMeshData.SkeletonId);
				m_Animator.SolveIK(meshSkeleton, ikSolverComponent, entityTransformMatrix);
				m_Animator.CalculateSkeletonTransforms(meshSkeleton);
			}
		}

		if (m_CurrentRuntimeState == RuntimeState::RUNNING) {
			IP_CORE_PROFILE_BEGIN("Physics Update");
			m_PhysicsSystem3D.Update();
			IP_CORE_PROFILE_POP();

			auto physicsEntitiesView = activeSceneRegistry.view<RigidBodyComponent>();

			for (entt::entity entity : physicsEntitiesView) {
				TransformComponent& transformComponent = activeSceneRegistry.get<TransformComponent>(entity);
				RigidBodyComponent& rigidBodyComponent = activeSceneRegistry.get<RigidBodyComponent>(entity);

				if (rigidBodyComponent.RigidBodyId.IsInvalid()) {
					continue;
				}

				transformComponent.Position = m_PhysicsSystem3D.GetBodyPosition(rigidBodyComponent.RigidBodyId);
				transformComponent.Rotation = m_PhysicsSystem3D.GetBodyRotation(rigidBodyComponent.RigidBodyId);
			}

			auto virtualCharactersView = activeSceneRegistry.view<VirtualCharacterComponent>();

			for (entt::entity entity : virtualCharactersView) {
				TransformComponent& entityTransform = GetComponent<TransformComponent>(entity);
				VirtualCharacterComponent& entityVirtualCharacter = GetComponent<VirtualCharacterComponent>(entity);
				m_PhysicsSystem3D.UpdateVirtualCharacter(dt, entityVirtualCharacter);
				JPH::Ref<JPH::CharacterVirtual> virtualCharacter = m_PhysicsSystem3D.GetVirtualCharacter(entityVirtualCharacter.VirtualCharacterContainerIndex);
				entityTransform.Position = PhysicsVec3ToVec3(virtualCharacter->GetPosition()) - entityVirtualCharacter.CapsuleOffset;
				entityTransform.Rotation = PhysicsQuatToQuat(virtualCharacter->GetRotation());
			}

			m_SceneCamera.OnUpdate(GameInput, dt);
			m_SceneRenderDetails.ViewProjectionMatrix = m_SceneCamera.GetViewProjectionMatrix();
			m_SceneRenderDetails.CameraPosition = m_SceneCamera.cameraPosition;
			m_SceneRenderDetails.AmbientLightColour = glm::vec3(0.1f);
		}

		m_CurrentScene.OnUpdate(dt);
	}

	void EngineLayer::OnNewFrame() {
		IcePickRenderer::EnableDepthTesting();
		IcePickRenderer::EnableDepthWrites();

		m_FrameBufferOne.Bind();
		m_FrameBufferOne.ClearColourTarget();
		m_FrameBufferOne.ClearDebugTarget();
		m_FrameBufferOne.ClearDepthTarget();

		m_FrameBufferTwo.Bind();
		m_FrameBufferTwo.ClearColourTarget();
	}

	void EngineLayer::OnPreRender() {
		m_CurrentFrameBuffer = FrameBufferEnum::ONE;
		SetRenderTargetFrameBuffer();
		IcePickRenderer::FrameBuffer& currentFrameBuffer = GetFrameBuffer(m_CurrentFrameBuffer);
		const unsigned int colourAndDebugBufferAttachments = 2;
		currentFrameBuffer.EnableRenderAttachments(colourAndDebugBufferAttachments);
	}

	void EngineLayer::OnEvent(Event& event) {

		if ((event.action == IP_PRESS) && (event.code == IP_KEY_S) && (event.mods & GLFW_MOD_SHIFT)) {
			IP_LOG("Shift-S pressed. Does nothing tho :3");
			event.flags |= IP_EVENT_HANDLED;
		}

		GameInput.OnEvent(event);
	}

	unsigned int EngineLayer::CreateTexture(std::filesystem::path texturePath, bool isNonLinearSpace) {
		return m_AssetLoader.LoadTexture(texturePath, isNonLinearSpace);
	}

	unsigned int EngineLayer::GetTextureRenderId(UUID textureId) {
		return m_AssetLoader.GetTextureRenderId(textureId);
	}

	UUID EngineLayer::LoadTextureFromAsset(std::filesystem::path assetPath) {
		return m_AssetLoader.LoadTextureFromAsset(assetPath);
	}

	SceneRenderDetails& EngineLayer::GetSceneRenderDetails() {
		return m_SceneRenderDetails;
	}

	void EngineLayer::UploadSceneRenderDetails() {
		m_SceneRenderDetailsUniformBuffer.Update(m_SceneRenderDetails);
	}

	void EngineLayer::SetRenderTargetDefault() {
		IcePickRenderer::FrameBuffer& currentFrameBuffer = GetFrameBuffer(m_CurrentFrameBuffer);
		currentFrameBuffer.UnBind();
	}

	void EngineLayer::SetRenderTargetFrameBuffer() {
		IcePickRenderer::FrameBuffer& currentFrameBuffer = GetFrameBuffer(m_CurrentFrameBuffer);
		currentFrameBuffer.Bind();
	}

	void EngineLayer::ReloadShaders() {
		m_AssetLoader.ReloadShaderPrograms();
	}

	void EngineLayer::GetEntityMatPixelData(int x, int y, void* pixelData) {
		IcePickRenderer::FrameBuffer& currentFrameBuffer = GetFrameBuffer(m_CurrentFrameBuffer);
		currentFrameBuffer.GetEntMatPixelData(x, y, pixelData);
	}

	void EngineLayer::OnRender(RenderPayload& payload) {
		IP_CORE_PROFILE_BEGIN("Engine layer render.");
		IcePickRenderer::SetDrawLineShader(m_AssetLoader.GetDefaultShaderProgram(ShaderLoader::LINE_SHADER));
		UploadSceneRenderDetails();
		unsigned int uniformBufferBindLocation = 0;
		m_SceneRenderDetailsUniformBuffer.Bind(uniformBufferBindLocation);

		m_CurrentScene.OnPreRender();
		RenderEntityMeshes();

#ifndef DIST
		IP_CORE_PROFILE_BEGIN("Debug physics render.");
		if (m_RenderDebugPhysics) {
			//m_PhysicsSystem3D.DebugRender();
		}
		IP_CORE_PROFILE_POP();
#endif

		IcePickRenderer::FlushLineRenderBuffer();
		IP_CORE_PROFILE_POP();

		IP_CORE_PROFILE_BEGIN("Terrain render.");
		m_TerrainSystem.RenderTerrain(m_AssetLoader.GetMaterialLoader(), m_AssetLoader.GetShaderLoader(), shared_from_this());
		IP_CORE_PROFILE_POP();

		m_CurrentFrameBuffer = FrameBufferEnum::TWO;
		SetRenderTargetFrameBuffer();
		PostProcessPass();

		IcePickRenderer::FrameBuffer& currentFrameBuffer = GetFrameBuffer(m_CurrentFrameBuffer);
		payload.FrameBufferID = currentFrameBuffer.GetAttachmentID(IcePickRenderer::FrameBuffer::COLOUR_TEXTURE);
	}

	void EngineLayer::CopyActiveFrameBufferToDefaultFrameBuffer() {
		SetRenderTargetDefault();
		FullScreenPass(FrameBufferCopyMaterialInstanceId);
		SetRenderTargetFrameBuffer();
	}

	void EngineLayer::PostProcessPass() {
		IcePickRenderer::DisableDepthTesting();
		IcePickRenderer::FrameBuffer& currentFrameBuffer = GetFrameBuffer(m_CurrentFrameBuffer);
		const unsigned int colourBufferAttachment = 1;
		currentFrameBuffer.EnableRenderAttachments(colourBufferAttachment);
		FullScreenPass(ToneMapperMaterialInstanceId);
	}

	void EngineLayer::RenderEntityMeshes() {
		glm::mat4 model = glm::mat4(1.0f);
		glm::mat3 normalMatrix = glm::mat3(1.0f);

		auto& activeSceneRegistry = GetActiveSceneRegistry();
		auto sceneView = activeSceneRegistry.view<MeshRendererComponent>();

		for (entt::entity entity : sceneView) {
			MeshRendererComponent& EntityMeshRendererComponent = activeSceneRegistry.get<MeshRendererComponent>(entity);
			TransformComponent& EntityTransformComponent = activeSceneRegistry.get<TransformComponent>(entity);

			if (!EntityMeshRendererComponent.MeshVisible)
				continue;

			if (EntityMeshRendererComponent.MeshType == ImportSettings::MeshType::SKELETAL_MESH) {
				IcePickRenderer::SkinnedMeshData& skinnedMeshData = m_AssetLoader.GetSkinnedMeshData(EntityMeshRendererComponent);
				Skeleton& meshSkeleton = m_AssetLoader.GetSkeletonById(skinnedMeshData.SkeletonId);
				meshSkeleton.UploadBoneData();
				meshSkeleton.Use();
			}

			model = glm::mat4(1.0f);
			model = glm::translate(model, EntityTransformComponent.Position);
			model *= glm::toMat4(EntityTransformComponent.Rotation);
			model = glm::scale(model, EntityTransformComponent.Scale);
			normalMatrix = glm::mat3(1.0f);
			normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));

			std::vector<IcePickRenderer::MeshNode>& meshNodes = m_AssetLoader.GetMeshNodes(EntityMeshRendererComponent);
			for (unsigned int i = 0; i < meshNodes.size(); i++) {
				int parentIndex = meshNodes[i].ParentNodeIndex;
				if (parentIndex == -1) {
					meshNodes[i].NodeGlobalTransform = meshNodes[i].NodeLocalTransform;
				}
				else {
					meshNodes[i].NodeGlobalTransform = meshNodes[parentIndex].NodeGlobalTransform * meshNodes[i].NodeLocalTransform;
				}
				RenderMeshNode(meshNodes[i], model, EntityMeshRendererComponent.MaterialSlots, entity);
			}
		}

	}

	IcePickRenderer::FrameBuffer& EngineLayer::GetFrameBuffer(EngineLayer::FrameBufferEnum frameBufferEnum) {
		if (frameBufferEnum == FrameBufferEnum::ONE) {
			return m_FrameBufferOne;
		}
		else {
			return m_FrameBufferTwo;
		}
	}

	void EngineLayer::RenderMeshNode(const IcePickRenderer::MeshNode& meshNode, glm::mat4& modelTransform, const std::vector<UUID>& materialSlots, const entt::entity entityId) {
		glm::mat4 meshWorldTransform = modelTransform * meshNode.NodeGlobalTransform;

		for (unsigned int i = 0; i < meshNode.VertexArrayIds.size(); i++) {
			IcePickRenderer::VertexArray& vertexArray = m_AssetLoader.GetMeshVertexArray(meshNode.VertexArrayIds[i]);
			unsigned int materialSlotIndex = meshNode.MaterialSlotIndices[i];

			UUID meshMaterialInstanceId = (materialSlotIndex != -1) ? materialSlots[materialSlotIndex] : UUID::Unitialised();
			const MaterialInstance& meshMaterialInstance = m_AssetLoader.GetMaterialInstance(meshMaterialInstanceId);
			MaterialBase& meshMaterialBase = m_AssetLoader.GetMaterialBase(meshMaterialInstance.MaterialBaseId);

			meshMaterialBase.BindMaterialInstanceParameters(shared_from_this(), meshMaterialInstance);

			glm::mat4 MVP = m_SceneRenderDetails.ViewProjectionMatrix * meshWorldTransform;
			glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(meshWorldTransform)));

			IcePickRenderer::ShaderProgram& materialBaseShader = m_AssetLoader.GetShaderProgram(meshMaterialBase.ShaderId);
			materialBaseShader.SetUniformMat4("u_MVP", MVP);
			materialBaseShader.SetUniformMat4("u_Modelmatrix", meshWorldTransform);
			materialBaseShader.SetUniformMat3("u_NormalMatrix", normalMatrix);
#ifndef DIST // Editor uniforms
			materialBaseShader.SetUniformUint32("u_EntityId", (uint32_t)entityId);
			materialBaseShader.SetUniformUint32("u_MaterialSlotIndex", (uint32_t)materialSlotIndex);
#endif
			IcePickRenderer::DrawMesh(vertexArray, materialBaseShader);
		}

		//for (const IcePickRenderer::MeshNode& meshNode : parent.ChildNodes) {
		//	RenderMeshNode(meshNode, meshWorldTransform, materialSlots, entityId);
		//}
	}

	void EngineLayer::ProcessMaterialsAndPipeline(MaterialBase& materialBase, MaterialInstance& materialInstance) {
		EngineAPI engineAPI{ shared_from_this() };
		materialBase.BindMaterialInstanceParameters(engineAPI, materialInstance);

		IcePickRenderer::FrameBuffer& activeFrameBuffer = (m_CurrentFrameBuffer == FrameBufferEnum::ONE) ? m_FrameBufferOne : m_FrameBufferTwo;
		IcePickRenderer::FrameBuffer& backgroundFrameBuffer = (m_CurrentFrameBuffer == FrameBufferEnum::TWO) ? m_FrameBufferOne : m_FrameBufferTwo;

		IcePickRenderer::ShaderProgram materialBaseShader = m_AssetLoader.GetShaderProgram(materialBase.ShaderId);
		for (size_t i{ 0 }; i < materialBase.MaterialReadRenderTextures.size(); i++) {
			auto& readRenderTexture = materialBase.MaterialReadRenderTextures[i];
			switch (readRenderTexture.TextureType) {
			case MaterialBaseReadRenderTexture::RenderTextureType::COLOUR:
			{
				const unsigned int colourTextureId = backgroundFrameBuffer.GetAttachmentID(IcePickRenderer::FrameBuffer::ATTACHMENT::COLOUR_TEXTURE);
				const unsigned int textureSlot = i + (unsigned int)materialBase.MaterialTextures.size();
				IcePickRenderer::Texture::Bind(colourTextureId, textureSlot);
				materialBaseShader.SetUniformInt32("u_SceneTextureSlot", textureSlot);
				break;
			}
			case MaterialBaseReadRenderTexture::RenderTextureType::ACTIVE_COLOUR:
			{
				const unsigned int colourTextureId = activeFrameBuffer.GetAttachmentID(IcePickRenderer::FrameBuffer::ATTACHMENT::COLOUR_TEXTURE);
				const unsigned int textureSlot = i + (unsigned int)materialBase.MaterialTextures.size();
				IcePickRenderer::Texture::Bind(colourTextureId, textureSlot);
				materialBaseShader.SetUniformInt32("u_SceneTextureSlot", textureSlot);
				break;
			}
			case MaterialBaseReadRenderTexture::RenderTextureType::DEPTH_STENCIL:
			{
				IP_ASSERT(!materialBase.WriteDepthTexture, "Reading from and writing to the depth texture simultaneously is undefined behaviour.");
				const unsigned int depthTextureId = activeFrameBuffer.GetDepthTextureID();
				const unsigned int textureSlot = i + (unsigned int)materialBase.MaterialTextures.size();
				IcePickRenderer::Texture::Bind(depthTextureId, textureSlot);
				materialBaseShader.SetUniformInt32("u_DepthTextureSlot", textureSlot);
				break;
			}
			default:
				break;
			}
		}

		if (materialBase.WriteDepthTexture) {
			IcePickRenderer::EnableDepthWrites();
		}
		else {
			IcePickRenderer::DisableDepthWrites();
		}


	}

	void EngineLayer::FullScreenPass(UUID materialInstanceId) {
		// Bloom pass
		MaterialInstance& frameBufferCopyMaterialInstance = m_AssetLoader.GetMaterialInstance(FrameBufferCopyMaterialInstanceId);
		MaterialBase& frameBufferCopyMaterialBase = m_AssetLoader.GetMaterialBase(frameBufferCopyMaterialInstance.MaterialBaseId);
		IcePickRenderer::ShaderProgram& copyTextureShader = m_AssetLoader.GetShaderLoader().GetShaderProgram(frameBufferCopyMaterialBase.ShaderId);
		IcePickRenderer::ShaderProgram& bloomThresholdShader = m_AssetLoader.GetShaderLoader().GetShaderProgram(BloomThresholdShaderId);
		IcePickRenderer::ShaderProgram& bloomUpScalingShader = m_AssetLoader.GetShaderLoader().GetShaderProgram(BloomUpscaleShaderId);
		IcePickRenderer::ShaderProgram& bloomDownScalingShader = m_AssetLoader.GetShaderLoader().GetShaderProgram(BloomDownscaleShaderId);
		IcePickRenderer::ShaderProgram& bloomApplyShader = m_AssetLoader.GetShaderLoader().GetShaderProgram(BloomApplyShaderId);
		
		IcePickRenderer::FrameBuffer& backgroundFrameBuffer = (m_CurrentFrameBuffer == FrameBufferEnum::TWO) ? m_FrameBufferOne : m_FrameBufferTwo;
		IcePickRenderer::FrameBuffer& currentFrameBuffer = GetFrameBuffer(m_CurrentFrameBuffer);
		IcePickRenderer::DisableAlphaBlending();
		m_RenderMipChain.BeginDownSample(backgroundFrameBuffer.GetColourAttachment(IcePickRenderer::FrameBuffer::ATTACHMENT::COLOUR_TEXTURE), bloomThresholdShader);
		m_RenderMipChain.DownSample(bloomDownScalingShader);

		IcePickRenderer::EnableAlphaBlending();
		IcePickRenderer::SetAlphaBlendFunction(IcePickRenderer::ADDITIVE);
		m_RenderMipChain.UpSample(bloomUpScalingShader);
		m_RenderMipChain.EndUpSample(backgroundFrameBuffer.GetColourAttachment(IcePickRenderer::FrameBuffer::ATTACHMENT::COLOUR_TEXTURE), bloomApplyShader);
		
		
		// Post bloom clean up
		currentFrameBuffer.Bind();
		glm::ivec2 windowSize = IcePickRenderer::GetRendererWindowSize();
		IcePickRenderer::SetViewportRegion({ 0, 0 }, { windowSize.x, windowSize.y });
		IcePickRenderer::SetAlphaBlendFunction(IcePickRenderer::ONE_MINUS_SRC);

		// Tone mapping pass
		IcePickRenderer::DisableAlphaBlending();
		MaterialInstance& materialInstance = m_AssetLoader.GetMaterialInstance(materialInstanceId);
		MaterialBase& materialBase = m_AssetLoader.GetMaterialBase(materialInstance.MaterialBaseId);
		ProcessMaterialsAndPipeline(materialBase, materialInstance);

		IcePickRenderer::ShaderProgram& materialBaseShader = m_AssetLoader.GetShaderProgram(materialBase.ShaderId);
		materialBaseShader.Use();
		IcePickRenderer::FullScreenPass();
		IcePickRenderer::EnableAlphaBlending();
	}

	void EngineLayer::OnBeginScene() {
		auto& activeSceneRegistry = GetActiveSceneRegistry();
		auto rigidBodiesView = activeSceneRegistry.view<RigidBodyComponent>();

		for (entt::entity entity : rigidBodiesView) {
			TransformComponent& entityTransform = GetComponent<TransformComponent>(entity);
			RigidBodyComponent& entityRigidBody = GetComponent<RigidBodyComponent>(entity);
			m_PhysicsSystem3D.MultiCreateAndAddBodyPrepare(entityTransform, entityRigidBody);
		}
		m_PhysicsSystem3D.MultiAddBodiesFinalize();

		auto virtualCharactersView = activeSceneRegistry.view<VirtualCharacterComponent>();

		for (entt::entity entity : virtualCharactersView) {
			TransformComponent& entityTransform = GetComponent<TransformComponent>(entity);
			VirtualCharacterComponent& entityVirtualCharacter = GetComponent<VirtualCharacterComponent>(entity);
			m_PhysicsSystem3D.CreateVirtualCharacter(entityTransform, entityVirtualCharacter);
		}

		auto scriptedEntitiesView = activeSceneRegistry.view<ScriptComponent>();
		for (entt::entity entity : scriptedEntitiesView) {
			ScriptComponent& entityScriptComponent = activeSceneRegistry.get<ScriptComponent>(entity);
			m_ScriptRunner.InitializeScriptComponent(entityScriptComponent, entity);        

			for (auto& scriptSlot : entityScriptComponent.ScriptSlots) {
				if (!scriptSlot.Active && scriptSlot.ScriptId != UUID::Unitialised()) //TODO verify conditional logic
					continue;

				Script& entityScript = m_ScriptRunner.GetScriptById(scriptSlot.ScriptId);

				if (!entityScript.IsValid)
					continue;

				sol::protected_function_result result = entityScript.OnCreateFunction(entityScriptComponent.Self);
				if (!result.valid()) {
					sol::error err = result;
					IP_LOG(err.what(), IP_ERROR_LOG);
					scriptSlot.Active = false;
				}
			}
		}
	}

	void EngineLayer::OnEndScene() {
		auto& activeSceneRegistry = GetActiveSceneRegistry();
		auto rigidBodiesView = activeSceneRegistry.view<RigidBodyComponent>();

		for (entt::entity entity : rigidBodiesView) {
			RigidBodyComponent& entityRigidBody = GetComponent<RigidBodyComponent>(entity);
			m_PhysicsSystem3D.MultiRemoveBodyPrepare(entityRigidBody);
		}
		m_PhysicsSystem3D.MultiRemoveBodiesFinalize();

		m_PhysicsSystem3D.DestroyAllVirtualCharacters();
	}

	void EngineLayer::OnDetach() {
		m_TerrainSystem.Destroy(m_AssetLoader.GetTextureLoader());
		m_AssetLoader.ShutDown();
		m_ScriptRunner.ShutDown();
		m_PhysicsSystem3D.Shutdown();
		DestroyRegistries();

		for (auto& renderTexture : m_RenderTextureStorage) {
			renderTexture.Destroy();
		}
		m_RenderTextureStorage.clear();
	}
}
