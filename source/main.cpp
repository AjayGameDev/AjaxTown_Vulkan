#include "Headers.h"


int main(int argc,char* argv[])
{
    Window window("Ajax Town",1920,1080);
    Context context(window);
    Swapchain swapchain(context);
    uint8_t maxFramesInFlight = swapchain.imageCount; // imageCount is 3 so you want 2 frames in flight to avoid latency and gpu utilization benifit
    uint8_t currentFrameIndex = 0;
    Renderer renderer(context,swapchain,maxFramesInFlight,RendererType::Forward,VK_SAMPLE_COUNT_8_BIT);
    Renderpass renderpass(context,renderer.GetRendererType(),renderer.GetSamplesCount());
    ImageManager imageManager(context);
    BufferManager bufferManager(context);
    Framebuffer framebuffer(context,swapchain,imageManager,renderpass,renderer.GetRendererType(),renderer.GetSamplesCount());
    // Shader handling
    //Shader triangleShader(context,"triangle",ShaderType::vertfrag);
    Shader standardShader(context,"standard",ShaderType::vert | ShaderType::frag);
    Shader postprocessingShader(context,"postProcessing",ShaderType::vert | ShaderType::frag);
    Shader cullingShader(context,"culling",ShaderType::comp);

    constexpr uint32_t maxDrawCount = 10000;

    struct Mesh
    {
        uint32_t    indexCount;
        uint32_t    instanceCount;
        uint32_t    indexOffset;
        int32_t     vertexOffset;
        uint32_t    firstInstance;
        uint32_t    materialIndex;
    };

    struct Material
    {
        uint32_t albedoIndex;
        uint32_t normalIndex;
        uint32_t rmaoIndex;
        uint32_t samplerIndex;

    };


    std::vector<Vertex_Standard> vertices;
    std::vector<uint32_t> indices;
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    std::vector<Sampler> samplers;

    uint32_t totalSpheres = 20;

    Model model_sphere("sphere.glb");
    for (int i = 0; i < totalSpheres; ++i)
    {
        Mesh mesh_sphere;
        mesh_sphere.indexCount    = model_sphere.GetIndices().size();
        mesh_sphere.indexOffset   = indices.size();
        mesh_sphere.vertexOffset  = vertices.size();
        mesh_sphere.instanceCount = 1;
        mesh_sphere.firstInstance = 0;
        mesh_sphere.materialIndex = 0;



        meshes.push_back(mesh_sphere);
    }

    materials.emplace_back(Material());
    materials.emplace_back(Material());
    samplers.emplace_back(Sampler(context));

    vertices.insert(vertices.end(),model_sphere.GetVertices().begin(),model_sphere.GetVertices().end());
    indices.insert(indices.end(),model_sphere.GetIndices().begin(),model_sphere.GetIndices().end());

    /*
    //Model model_revolver("Webley.obj");
    //Model model_shotgun("Shotgun.obj");
    Model model_shotgun ("sphere.glb");
    Model model_revolver("revolver.glb");
    Mesh mesh_shotgun{},mesh_revolver{};
    Material material_shotgun{},material_revolver{};
    Sampler sampler(context);
 




    mesh_shotgun.indexCount    = model_shotgun.GetIndices().size();
    mesh_shotgun.indexOffset   = indices.size();
    mesh_shotgun.vertexOffset  = vertices.size();
    mesh_shotgun.instanceCount = 1;
    mesh_shotgun.firstInstance = 0;
    mesh_shotgun.materialIndex = 0;

    meshes.push_back(mesh_shotgun);
    vertices.insert(vertices.end(),model_shotgun.GetVertices().begin(),model_shotgun.GetVertices().end());
    indices.insert(indices.end(),model_shotgun.GetIndices().begin(),model_shotgun.GetIndices().end());
    materials.push_back(std::move(material_shotgun));

    mesh_revolver.indexCount    = model_revolver.GetIndices().size();
    mesh_revolver.indexOffset   = indices.size();
    mesh_revolver.vertexOffset  = vertices.size();
    mesh_revolver.instanceCount = 1;
    mesh_revolver.firstInstance = 0;
    mesh_revolver.materialIndex = 1;

    meshes.push_back(mesh_revolver);
    materials.push_back(std::move(material_revolver));
    vertices.insert(vertices.end(),model_revolver.GetVertices().begin(),model_revolver.GetVertices().end());
    indices.insert(indices.end(),model_revolver.GetIndices().begin(),model_revolver.GetIndices().end());

    samplers.push_back(std::move(sampler));

    */

    Camera camera; // main camera
    float deltaX = 0,deltaY = 0,targetDistance = -1.0f;
    float x = 0 ,y = 0,z = 0;
    float yaw = 0,pitch = 0,sensitivity = .25f;
    Transform transform_camera(0,0,-1.0f);

    camera.GenerateViewProjectionMatrix(transform_camera);



    std::vector<Transform> transforms;
    transforms.reserve(totalSpheres);
    for (int i = 0; i < totalSpheres; ++i)
    {
        transforms.emplace_back(0,0,0,1);
    }

    //Transform transform_shotgun(0,0,0,1),transform_revolver(0,0,0,1); // object transform
    //transforms.push_back(transform_shotgun);
    //transforms.push_back(transform_revolver);

    const size_t vertexBufferSize                =    sizeof(Vertex_Standard)  * vertices.size();
    const size_t indexBufferSize                 =    sizeof(uint32_t)  * indices.size();
    const size_t transformsBufferSize            =    sizeof(Transform) * transforms.size();
    const size_t meshesBufferSize                =    sizeof(Mesh) * meshes.size();
    const size_t modelMatricesBufferSize         =    sizeof(Matrix4) * transforms.size();
    constexpr size_t drawCommandsBufferSize      =    sizeof(VkDrawIndexedIndirectCommand) * maxDrawCount;
    constexpr size_t drawCountBufferSize         =    sizeof(uint32_t);
    const size_t materialsBufferSize             =    sizeof(Material) * materials.size();
    //const size_t samplersBufferSize              =    sizeof(Sampler) * samplers.size();

    Buffer buffer_vertex           =   bufferManager.CreateBuffer( vertexBufferSize         , VK_BUFFER_USAGE_VERTEX_BUFFER_BIT    |  VK_BUFFER_USAGE_TRANSFER_DST_BIT                                             ,  VMA_MEMORY_USAGE_GPU_ONLY);
    Buffer buffer_index            =   bufferManager.CreateBuffer( indexBufferSize          , VK_BUFFER_USAGE_INDEX_BUFFER_BIT     |  VK_BUFFER_USAGE_TRANSFER_DST_BIT                                             ,  VMA_MEMORY_USAGE_GPU_ONLY);
    Buffer buffer_drawCommands     =   bufferManager.CreateBuffer( drawCommandsBufferSize   , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT   |  VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT                                          ,  VMA_MEMORY_USAGE_GPU_ONLY);
    Buffer buffer_drawCount        =   bufferManager.CreateBuffer( drawCountBufferSize      , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT   |  VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT       ,  VMA_MEMORY_USAGE_GPU_ONLY); // dst is used for vkCmdFillBuffer to reset count before starting new frame
    Buffer buffer_modelMatrices    =   bufferManager.CreateBuffer( modelMatricesBufferSize  , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT   |  VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT                                    ,  VMA_MEMORY_USAGE_GPU_ONLY);
    Buffer buffer_meshes           =   bufferManager.CreateBuffer( meshesBufferSize         , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT   |  VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT ,  VMA_MEMORY_USAGE_GPU_ONLY);
    Buffer buffer_materials        =   bufferManager.CreateBuffer( materialsBufferSize      , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT   |   VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,  VMA_MEMORY_USAGE_GPU_ONLY);
    //Buffer buffer_samplers         =   bufferManager.CreateBuffer( samplersBufferSize       , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT   | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT  ,  VMA_MEMORY_USAGE_GPU_ONLY);
    //Buffer buffer_transforms       =   bufferManager.CreateBuffer( transformsBufferSize     , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT   |  VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT ,  VMA_MEMORY_USAGE_GPU_ONLY);
    //Buffer buffer_transforms       =   bufferManager.CreateBuffer( transformsBufferSize     , VK_BUFFER_USAGE_STORAGE_BUFFER_BIT   |  VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT  ,  VMA_MEMORY_USAGE_CPU_TO_GPU);
    std::vector<Buffer> buffer_transforms;
    std::vector<void*> mappedPointer_transforms;
    std::vector<Transform*> bufferReference_transforms;

    buffer_transforms.reserve(maxFramesInFlight);
    mappedPointer_transforms.reserve(maxFramesInFlight);
    bufferReference_transforms.reserve(maxFramesInFlight);

    // transfer data to buffers

    for (int i = 0; i < maxFramesInFlight; ++i)
    {
        buffer_transforms.push_back(bufferManager.CreateBuffer(transformsBufferSize,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, VMA_MEMORY_USAGE_CPU_TO_GPU));

        void* mappedPointer = nullptr;
        vmaMapMemory(context.allocator,buffer_transforms[i].allocation,&mappedPointer);
        mappedPointer_transforms.push_back(mappedPointer);

        bufferReference_transforms.push_back(static_cast<Transform*>(mappedPointer_transforms[i]));
    }

    //void* mappedPointer_transforms;
    //vmaMapMemory(context.allocator,buffer_transforms.allocation,&mappedPointer_transforms);
    //Transform* bufferReference_transforms = static_cast<Transform*>(mappedPointer_transforms);

    Buffer stagingBuffer_vertex = bufferManager.CreateBuffer(vertexBufferSize,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VMA_MEMORY_USAGE_CPU_ONLY);
    stagingBuffer_vertex.CopyData(vertices.data(),vertexBufferSize);
    bufferManager.CopyBuffer(&stagingBuffer_vertex,&buffer_vertex);

    Buffer stagingBuffer_index = bufferManager.CreateBuffer(indexBufferSize,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VMA_MEMORY_USAGE_CPU_ONLY);
    stagingBuffer_index.CopyData(indices.data(),indexBufferSize);
    bufferManager.CopyBuffer(&stagingBuffer_index,&buffer_index);

    Buffer stagingBuffer_meshes   = bufferManager.CreateBuffer(meshesBufferSize,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VMA_MEMORY_USAGE_CPU_ONLY);
    stagingBuffer_meshes.CopyData(meshes.data(),meshesBufferSize);
    bufferManager.CopyBuffer(&stagingBuffer_meshes,&buffer_meshes);




    //Buffer stagingBuffer_samplers = bufferManager.CreateBuffer(samplersBufferSize,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VMA_MEMORY_USAGE_CPU_ONLY);
    //stagingBuffer_samplers.CopyData(samplers.data(),samplersBufferSize);
    //bufferManager.CopyBuffer(&stagingBuffer_samplers,&buffer_samplers);

    //Buffer stagingBuffer_transforms = bufferManager.CreateBuffer(transformsBufferSize,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VMA_MEMORY_USAGE_CPU_ONLY);
    //stagingBuffer_transforms.CopyData(transforms.data(),transformsBufferSize);
    //bufferManager.CopyBuffer(&stagingBuffer_transforms,&buffer_transforms);

    Image texture_diffuse_shotgun(context);
    Image texture_normal_shotgun(context);
    Image texture_rmao_shotgun(context);
    Image texture_diffuse_revolver(context);
    //imageManager.Create2DImage(texture_diffuse_shotgun,1024,1024,VK_FORMAT_R8G8B8A8_SRGB,VMA_MEMORY_USAGE_GPU_ONLY);
    imageManager.UploadImageDataToGPU(texture_diffuse_shotgun,"Shotgun_Shotgun_diffuse",bufferManager);
    imageManager.UploadImageDataToGPU(texture_normal_shotgun,"Shotgun_Shotgun_normal",bufferManager);
    imageManager.UploadImageDataToGPU(texture_rmao_shotgun,"Shotgun_Shotgun_rmao",bufferManager);

    imageManager.UploadImageDataToGPU(texture_diffuse_revolver,"revolver_diffuse",bufferManager);

    // Descriptor Management
    Descriptor descriptor(context); // This should be destroyed after pipeline and pipeline layout
    descriptor.CreateMemoryPool();
    descriptor.CreateGlobalSetLayout();
    descriptor.CreateComputeSetLayout();
    descriptor.AllocateGlobalSet();
    descriptor.AllocateComputeSet();
    //descriptor.UpdateGlobalSet(framebuffer);

    //materials[0].albedoIndex   = descriptor.RegisterImage_Global_TextureArray(texture_diffuse_shotgun.imageView);
    //materials[0].samplerIndex  = descriptor.RegisterSampler_Global(samplers[0].GetHandle());
    //materials[1].albedoIndex  = descriptor.RegisterImage_Global_TextureArray(texture_diffuse_revolver.imageView);
    //materials[1].samplerIndex = descriptor.RegisterSampler_Global(samplers[0].GetHandle());
    uint32_t samplerIndex = descriptor.RegisterSampler_Global(samplers[0].GetHandle());

    materials[0].albedoIndex   = descriptor.RegisterImage_Global_TextureArray(texture_diffuse_shotgun.imageView);
    materials[0].normalIndex   = descriptor.RegisterImage_Global_TextureArray(texture_normal_shotgun.imageView);
    materials[0].rmaoIndex     = descriptor.RegisterImage_Global_TextureArray(texture_rmao_shotgun.imageView);
    materials[0].samplerIndex  = samplerIndex;
    materials[1].albedoIndex   = descriptor.RegisterImage_Global_TextureArray(texture_diffuse_revolver.imageView);
    materials[1].samplerIndex  = samplerIndex;
    descriptor.RegisterImage_Global_InputAttachment(framebuffer.resolvedImage.imageView);

    descriptor.UpdateComputeSet(buffer_drawCommands,buffer_drawCount);


    Buffer stagingBuffer_materials = bufferManager.CreateBuffer(materialsBufferSize,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VMA_MEMORY_USAGE_CPU_ONLY);
    stagingBuffer_materials.CopyData(materials.data(),materialsBufferSize);
    bufferManager.CopyBuffer(&stagingBuffer_materials,&buffer_materials);

    // 128 bytes are widely supported but some devices support upto 256 bytes so check hardware capabilities
    struct PushConstantData_Compute
    {
        uint64_t transformsAddress;
        uint64_t modelMatricesAddress;
        uint64_t meshesAddress;
        uint32_t meshCount;
    }pushConstantData_compute;

    pushConstantData_compute.transformsAddress    = buffer_transforms[currentFrameIndex].GetAddress();
    pushConstantData_compute.modelMatricesAddress = buffer_modelMatrices.GetAddress();
    pushConstantData_compute.meshesAddress        = buffer_meshes.GetAddress();
    pushConstantData_compute.meshCount            = meshes.size();
    PushConstant pushConstant_compute(VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(PushConstantData_Compute));

    struct PushConstantData_ForwardRendering
    {
        Matrix4  viewProjectionMatrix;
        uint64_t modelMatricesAddress;
        uint64_t materialsAddress;
    }pushConstantData_forwardRendering;

    memcpy(pushConstantData_forwardRendering.viewProjectionMatrix,camera.viewProjectionMatrix,sizeof(Matrix4)); // bcz it is decalred as typedef float model[4][4] instead of a struct Matrix4 { float[4][4] model };
    pushConstantData_forwardRendering.modelMatricesAddress = buffer_modelMatrices.GetAddress();
    pushConstantData_forwardRendering.materialsAddress     = buffer_materials.GetAddress();

    PushConstant pushConstant_forwardRendering(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(PushConstantData_ForwardRendering));

    GraphicsPipeline forwardLightingGraphicsPipeline =  GraphicsPipelineBuilder()
                                            .InputAssembly(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST)
                                            .VertexInput(GraphicsPipelineBuilder::VertexInputTypes::VERTEX_FORMAT_STANDARD)
                                            .SetDynamicState(GraphicsPipelineBuilder::DynamicStateType::ViewportAndScissor)
                                            .SetVertexShader(standardShader.GetVertexShaderModule())
                                            .SetFragmentShader(standardShader.GetFragmentShaderModule())
                                            .SetDepth(true,true,VK_COMPARE_OP_GREATER)
                                            .SetRasterizationCullMode(VK_CULL_MODE_BACK_BIT) // for some reason cull mode front looks normal than cull mode back
                                            .SetRasterizationFrontFace(VK_FRONT_FACE_CLOCKWISE) // y-axis flip in projection matrix reversed the winding order so use clockwise face so you can use cull mode back properly
                                            .SetMultiSampling(renderer.GetSamplesCount(),false,false)
                                            .AddColorblendAttachment(4,GraphicsPipelineBuilder::BlendingType::OPAQUE,1) // 4 attachments to write directly to final image
                                            .AddPushConstant(pushConstant_forwardRendering.GetHandle())
                                            .AddDescriptorSet(descriptor.GetGlobalSetLayout())
                                            .Build(renderpass.GetHandle(),0,context);

    GraphicsPipeline forwardPostprocessingGraphicsPipeline =  GraphicsPipelineBuilder()
                                            .InputAssembly(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST)
                                            .VertexInput(GraphicsPipelineBuilder::VertexInputTypes::VERTEX_FORMAT_NONE)
                                            .SetDynamicState(GraphicsPipelineBuilder::DynamicStateType::ViewportAndScissor)
                                            .SetVertexShader(postprocessingShader.GetVertexShaderModule())
                                            .SetFragmentShader(postprocessingShader.GetFragmentShaderModule())
                                            .SetDepth(false,false)
                                            .SetRasterizationCullMode(VK_CULL_MODE_NONE)
                                            .AddColorblendAttachment(4,GraphicsPipelineBuilder::BlendingType::OPAQUE,1) // 4 attachments to write directly to final image
                                            .AddDescriptorSet(descriptor.GetGlobalSetLayout())
                                            .Build(renderpass.GetHandle(),1,context);


    ComputePipeline cullingComputePipeline = ComputePipelineBuilder()
                                             .SetComputeShader(cullingShader.GetComputeShaderModule())
                                             .AddPushConstant(pushConstant_compute.GetHandle())
                                             .AddDescriptorSetLayout(descriptor.GetComputeSetLayout())
                                             .Build(context);



    //************************************************************************************************************************************************************************

    EntityManager entityManager;
    Entity player = entityManager.CreateEntity();
    Entity enemy  = entityManager.CreateEntity();

    //std::cout << "\nplayer: " << player;
    //std::cout << "\nenemy: "  << enemy;
    //std::cout << "\nTotal Entities: " << entityManager.GetEntityCount();
    Transform player_transform{0,0,0};
    Transform enemy_transform{1,1,1};

    ComponentManager<Transform> components_transform;
    components_transform.AddComponent(player,player_transform);
    components_transform.AddComponent(enemy,enemy_transform);
    Transform& temp = components_transform.GetComponent(1);
    temp.positionScale = {4,4,4,1};

    //components_transform.DebugInfo(std::cout);

    ComponentManager<Camera> components_camera;
    Camera playerCamera;
    components_camera.AddComponent(player,playerCamera);
    //components_camera.DebugInfo(std::cout);

    Vector3 position(0,0,-1);
    // orbiting camera controls
    Vector3 targetPosition(0),panDisplacement(0);
    float targetCameraDistance = 1.0f;
    float panSpeed = 0.001f;
    bool focusCameraPressed = false;
    //************************************************************************************************************************************************************************
    Physics physics;

    Vector3_double start;
    Vector3 offset(.1f,0,0);

    for (int i = 0; i < totalSpheres; ++i)
    {
        transforms[i].SetPosition(start.ToVector3());
        physics.particles.push_back(start);
        physics.particles[i].inverse_mass = 20.0f;
        start = start + offset;
    }

    physics.particles[0].inverse_mass  = 0;

    for (int i = 0; i < totalSpheres - 1; ++i)
    {
        physics.AddDistanceContraint(i,i+1,0); // or use 1e-8 from miles macklin paper video
    }

    GameTime time;
    bool simulatePhysics = false;

    while (!window.ShouldCloseWindow())
    {

        time.Update();
        currentFrameIndex = renderer.GetCurrentFrameIndex();
        window.GetInput(deltaX,deltaY,targetCameraDistance,x,y,z,focusCameraPressed);
        yaw   += deltaX * sensitivity;
        pitch -= deltaY * sensitivity;

        if (time.deltaTime > 0 && simulatePhysics)
        {
            //std::cout << "Delta time: " << time.deltaTime << "  Current Position : " << physics.GetPosition(1).x << ", "<< physics.GetPosition(1).y << ", "<< physics.GetPosition(1).z << "\n";
            physics.Update(time.deltaTime);
        }

        for (int i = 0; i < totalSpheres; ++i)
        {
            transforms[i].SetPosition(physics.GetPosition(i));
        }


        if (focusCameraPressed)
        {
            targetPosition = Vector3(0);
            focusCameraPressed = false;
            simulatePhysics = true;
        }

        panDisplacement = transform_camera.GetRight() * x  * panSpeed + transform_camera.GetUp() * y * panSpeed;
        targetPosition = targetPosition + panDisplacement;

        transform_camera.SetRotationEuler(yaw,pitch,0);
        position = targetPosition - (transform_camera.GetForward() * targetCameraDistance);
        transform_camera.SetPosition(position);

        camera.GenerateViewProjectionMatrix(transform_camera);
        memcpy(pushConstantData_forwardRendering.viewProjectionMatrix,camera.viewProjectionMatrix,sizeof(Matrix4)); // bcz it is decalred as typedef float model[4][4] instead of a struct Matrix4 { float[4][4] model };

        //stagingBuffer_transforms.CopyData(transforms.data(),transformsBufferSize);
        //bufferManager.CopyBuffer(&stagingBuffer_transforms,&buffer_transforms);


        renderer.AcquireImage();

        memcpy(bufferReference_transforms[currentFrameIndex],transforms.data(),transformsBufferSize);

        //renderer.ResetComputeCommandBuffer();  // not necessary as we are using VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT
        renderer.BeginComputeCommandBuffer();

        renderer.ResetDrawCountBuffer(buffer_drawCount.GetHandle()); // it's a command so record it inside a command buffer
        renderer.ResetDrawCountBarrier(buffer_drawCount.GetHandle()); // reset drawcount to 0 before using it

        renderer.BindComputePipeline(cullingComputePipeline.GetPipeline()); // Bind compute pipeline
        renderer.BindDescriptorSetCompute(cullingComputePipeline.GetPipelineLayout(), descriptor.GetComputeSet()); // Bind compute descriptor set
        pushConstantData_compute.transformsAddress = buffer_transforms[currentFrameIndex].GetAddress();
        renderer.PushConstant_compute(cullingComputePipeline.GetPipelineLayout(),VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(PushConstantData_Compute),&pushConstantData_compute); // push constant data

        // should change to different value
        renderer.DispatchComputeShader((meshes.size() + 63) / 64, 1, 1); // dispatch compute shader in batches of 32 or 64 and keep it in numThreads of compute shader too

        //renderer.ComputeToIndirectBarrier(buffer_drawCommands.GetHandle(),buffer_drawCount.GetHandle()); // it is a command so should be recorded within command buffer
        renderer.EndComputeCommandBuffer();

        renderer.SubmitComputeQueue();

        //renderer.ResetGraphicsCommandBuffer(); // not necessary as we are using VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT

        renderer.BeginGraphicsCommandBuffer();
        renderer.SetViewportScissor();

        renderer.BeginRenderpass(renderpass.GetHandle(), framebuffer.GetCurrentFramebuffer(renderer.GetCurrentImageIndex()));



        VkDeviceSize offset = 0;
        renderer.BindGraphicsPipeline(forwardLightingGraphicsPipeline.GetPipeline());
        renderer.BindDescriptorSetGraphics(forwardLightingGraphicsPipeline.GetPipelineLayout(), descriptor.GetGlobalSet()); // This will only work if both pipelines have same layout
        renderer.BindVertexBuffer(0, 1, buffer_vertex.handle, offset);
        renderer.BindIndexBuffer(buffer_index.handle, offset, VK_INDEX_TYPE_UINT32);

        renderer.PushConstant_graphics(forwardLightingGraphicsPipeline.GetPipelineLayout(),VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(PushConstantData_ForwardRendering),&pushConstantData_forwardRendering); // push constant data


        renderer.DrawIndexedIndirectCount(buffer_drawCommands.GetHandle(), 0, buffer_drawCount.GetHandle(), 0, maxDrawCount, sizeof(VkDrawIndexedIndirectCommand)); // max draw might change

        renderer.NextSubpass();

        renderer.BindGraphicsPipeline(forwardPostprocessingGraphicsPipeline.GetPipeline());
        renderer.BindDescriptorSetGraphics(forwardPostprocessingGraphicsPipeline.GetPipelineLayout(),descriptor.GetGlobalSet()); // bind twice if layout is different

        renderer.Draw(3, 1, 0, 0); // drawing fullscreen triangle instead of a quad

        renderer.EndRenderpass();
        renderer.EndGraphicsCommandBuffer();

        renderer.SubmitGraphicsQueue();
        renderer.PresentImage();
        renderer.AdvanceFrame();
    }
    for (int i = 0; i < maxFramesInFlight; ++i)
    {
        vmaUnmapMemory(context.allocator,buffer_transforms[i].allocation);
    }

    return 0;
}