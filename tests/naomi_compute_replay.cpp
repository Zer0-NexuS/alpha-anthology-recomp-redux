// Private shader replay. Uses the production HLSL compiled to SPIR-V on the
// developer reference device; it is never linked into a Windows player.
#include "draw_packet.h"
#include "dream/render/background.h"
#include "dream/render/vk/context.h"
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>

static void require(VkResult r,const char* name){if(r!=VK_SUCCESS)throw std::runtime_error(name);}
static std::vector<std::uint32_t> read(const std::string& name){
    std::ifstream f(name,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<=0||std::uint64_t(f.tellg())%4)throw std::runtime_error("Invalid replay input: "+name);
    std::vector<std::uint32_t> data(std::size_t(f.tellg())/4);f.seekg(0);f.read(reinterpret_cast<char*>(data.data()),data.size()*4);
    if(!f)throw std::runtime_error("Short replay input: "+name);return data;
}
struct Buffer {
    VkDevice device;VkBuffer buffer=VK_NULL_HANDLE;VkDeviceMemory memory=VK_NULL_HANDLE;void* mapped=nullptr;std::size_t bytes;
    Buffer(dream::render::vk::Context& ctx,const std::vector<std::uint32_t>& data,bool uniform=false):device(ctx.device()),bytes(std::max<std::size_t>(4,data.size()*4)){
        VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};ci.size=bytes;ci.usage=uniform?VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT:VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        require(vkCreateBuffer(device,&ci,nullptr,&buffer),"create replay buffer");VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device,buffer,&req);
        VkPhysicalDeviceMemoryProperties props{};vkGetPhysicalDeviceMemoryProperties(ctx.physical_device(),&props);unsigned type=props.memoryTypeCount;
        for(unsigned i=0;i<props.memoryTypeCount;++i)if((req.memoryTypeBits&(1u<<i))&&(props.memoryTypes[i].propertyFlags&(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))==(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){type=i;break;}
        if(type==props.memoryTypeCount)throw std::runtime_error("No coherent replay memory");
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};alloc.allocationSize=req.size;alloc.memoryTypeIndex=type;
        require(vkAllocateMemory(device,&alloc,nullptr,&memory),"allocate replay memory");require(vkBindBufferMemory(device,buffer,memory,0),"bind replay buffer");require(vkMapMemory(device,memory,0,bytes,0,&mapped),"map replay memory");
        if(!data.empty())std::memcpy(mapped,data.data(),data.size()*4);else std::memset(mapped,0,bytes);
    }
    ~Buffer(){if(mapped)vkUnmapMemory(device,memory);if(buffer)vkDestroyBuffer(device,buffer,nullptr);if(memory)vkFreeMemory(device,memory,nullptr);}
};
int main(int argc,char** argv){try{
    if(argc!=4)throw std::runtime_error("usage: naomi-compute-replay capture-prefix shader.spv output.rgba");
    auto stream=read(std::string(argv[1])+".ta"),regs=read(std::string(argv[1])+".regs"),vram=read(std::string(argv[1])+".vram");
    if(regs.size()!=2048||vram.size()!=4194304)throw std::runtime_error("NAOMI capture dimensions differ");
    dream::render::DisplayList decoder;decoder.feed_stream(stream.data(),stream.size());auto& frame=decoder.frame();
    dream::render::add_background(frame,regs.data(),reinterpret_cast<const std::uint8_t*>(vram.data()),vram.size()*4);
    dream::render::FramebufferInfo target;if(!dream::render::describe_write_framebuffer(regs.data(),640,480,target))throw std::runtime_error("Unsupported framebuffer");
    auto commands=alpha::naomi::prepare_geometry(frame,target.width,target.height);
    auto tiles=alpha::naomi::prepare_tiles(commands,target.width,target.height);
    std::vector<std::uint32_t> raw(commands.size()*40);std::memcpy(raw.data(),commands.data(),raw.size()*4);
    if(const auto* prefix=std::getenv("ALPHA_NAOMI_PACKET_PREFIX")) {
        auto save=[&](const char* suffix,const auto& data){std::ofstream f(std::string(prefix)+suffix,std::ios::binary);f.write(reinterpret_cast<const char*>(data.data()),data.size()*4);if(!f)throw std::runtime_error("Write replay packet");};
        save(".commands",raw);save(".tiles",tiles);
    }
    dream::render::vk::Context ctx;if(!ctx.create({},false))throw std::runtime_error(ctx.error());
    std::vector<std::uint32_t> pixels(target.width*target.height),constants{target.width,target.height,std::uint32_t(vram.size()*4-1),0};
    Buffer b0(ctx,raw),b1(ctx,vram),b2(ctx,regs),b3(ctx,tiles),b4(ctx,pixels),b5(ctx,pixels),b6(ctx,constants,true);
    Buffer* buffers[]={&b0,&b1,&b2,&b3,&b4,&b5,&b6};auto device=ctx.device();
    VkDescriptorSetLayoutBinding bindings[7]{};for(unsigned i=0;i<7;++i){bindings[i].binding=i;bindings[i].descriptorType=i==6?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;bindings[i].descriptorCount=1;bindings[i].stageFlags=VK_SHADER_STAGE_COMPUTE_BIT;}
    VkDescriptorSetLayoutCreateInfo lci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};lci.bindingCount=7;lci.pBindings=bindings;VkDescriptorSetLayout setLayout;require(vkCreateDescriptorSetLayout(device,&lci,nullptr,&setLayout),"create replay descriptor layout");
    VkDescriptorPoolSize sizes[]={{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,6},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1}};VkDescriptorPoolCreateInfo pci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};pci.maxSets=1;pci.poolSizeCount=2;pci.pPoolSizes=sizes;VkDescriptorPool pool;require(vkCreateDescriptorPool(device,&pci,nullptr,&pool),"create replay pool");
    VkDescriptorSetAllocateInfo sai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};sai.descriptorPool=pool;sai.descriptorSetCount=1;sai.pSetLayouts=&setLayout;VkDescriptorSet set;require(vkAllocateDescriptorSets(device,&sai,&set),"allocate replay descriptors");
    VkDescriptorBufferInfo info[7]{};VkWriteDescriptorSet writes[7]{};for(unsigned i=0;i<7;++i){info[i]={buffers[i]->buffer,0,buffers[i]->bytes};writes[i]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};writes[i].dstSet=set;writes[i].dstBinding=i;writes[i].descriptorCount=1;writes[i].descriptorType=bindings[i].descriptorType;writes[i].pBufferInfo=&info[i];}vkUpdateDescriptorSets(device,7,writes,0,nullptr);
    auto code=read(argv[2]);VkShaderModuleCreateInfo sci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};sci.codeSize=code.size()*4;sci.pCode=code.data();VkShaderModule shader;require(vkCreateShaderModule(device,&sci,nullptr,&shader),"create replay shader");
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};plci.setLayoutCount=1;plci.pSetLayouts=&setLayout;VkPipelineLayout layout;require(vkCreatePipelineLayout(device,&plci,nullptr,&layout),"create replay pipeline layout");
    VkComputePipelineCreateInfo cp{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};cp.layout=layout;cp.stage={VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};cp.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;cp.stage.module=shader;cp.stage.pName="main";VkPipeline pipeline;require(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&cp,nullptr,&pipeline),"create replay pipeline");
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};cpi.queueFamilyIndex=ctx.queue_family();VkCommandPool commandPool;require(vkCreateCommandPool(device,&cpi,nullptr,&commandPool),"create replay command pool");
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};cai.commandPool=commandPool;cai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;cai.commandBufferCount=1;VkCommandBuffer cmd;require(vkAllocateCommandBuffers(device,&cai,&cmd),"allocate replay command buffer");
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};require(vkBeginCommandBuffer(cmd,&bi),"begin replay");vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,nullptr);vkCmdDispatch(cmd,(target.width+15)/16,(target.height+15)/16,1);
    VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};barrier.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_HOST_READ_BIT;vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&barrier,0,nullptr,0,nullptr);require(vkEndCommandBuffer(cmd),"end replay");
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;require(vkQueueSubmit(ctx.queue(),1,&submit,VK_NULL_HANDLE),"submit replay");require(vkQueueWaitIdle(ctx.queue()),"wait replay");
    std::ofstream out(argv[3],std::ios::binary);out.write(static_cast<const char*>(b4.mapped),pixels.size()*4);if(!out)throw std::runtime_error("write replay pixels");
    std::cout<<"{\"passed\":true,\"triangles\":"<<commands.size()<<",\"width\":"<<target.width<<",\"height\":"<<target.height<<",\"device\":\""<<ctx.caps().device_name<<"\",\"windows_gpu_execution\":false}\n";
    vkDestroyCommandPool(device,commandPool,nullptr);vkDestroyPipeline(device,pipeline,nullptr);vkDestroyPipelineLayout(device,layout,nullptr);vkDestroyShaderModule(device,shader,nullptr);vkDestroyDescriptorPool(device,pool,nullptr);vkDestroyDescriptorSetLayout(device,setLayout,nullptr);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
