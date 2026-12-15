// Private native shader replay device; never a player backend or fallback.
#pragma once
#include "draw_packet.h"
#include "../src/gpu/encoded_upload.h"
#include "dream/render/vk/context.h"
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>

namespace alpha::naomi::test {
inline void checked(VkResult result,const char* what){if(result!=VK_SUCCESS)throw std::runtime_error(what);}
inline std::vector<std::uint32_t> words(const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f||f.tellg()<=0||std::uint64_t(f.tellg())%4)throw std::runtime_error("Invalid native shader: "+path);std::vector<std::uint32_t> data(std::size_t(f.tellg())/4);f.seekg(0);f.read(reinterpret_cast<char*>(data.data()),data.size()*4);if(!f)throw std::runtime_error("Short native shader");return data;}
class ComputeDevice {
    dream::render::vk::Context context_;
    VkDescriptorSetLayout descriptorLayout_{};VkPipelineLayout layout_{};VkDescriptorPool pool_{};VkDescriptorSet descriptors_{};
    VkShaderModule shaders_[2]{};VkPipeline pipelines_[2]{};VkCommandPool commands_{};VkCommandBuffer command_{};
    struct Buffer {
        VkDevice device;VkBuffer buffer{};VkDeviceMemory memory{};void* mapped=nullptr;std::size_t size;
        Buffer(dream::render::vk::Context& ctx,const void* data,std::size_t count,bool uniform):device(ctx.device()),size(std::max<std::size_t>(4,count)){
            VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};c.size=size;c.usage=uniform?VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT:VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;c.sharingMode=VK_SHARING_MODE_EXCLUSIVE;checked(vkCreateBuffer(device,&c,nullptr,&buffer),"Create shader replay buffer");
            VkMemoryRequirements need{};vkGetBufferMemoryRequirements(device,buffer,&need);VkPhysicalDeviceMemoryProperties properties{};vkGetPhysicalDeviceMemoryProperties(ctx.physical_device(),&properties);unsigned type=properties.memoryTypeCount;
            for(unsigned i=0;i<properties.memoryTypeCount;++i)if((need.memoryTypeBits&(1u<<i))&&(properties.memoryTypes[i].propertyFlags&(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))==(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){type=i;break;}
            if(type==properties.memoryTypeCount)throw std::runtime_error("No coherent shader replay memory");VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=need.size;a.memoryTypeIndex=type;checked(vkAllocateMemory(device,&a,nullptr,&memory),"Allocate shader replay memory");checked(vkBindBufferMemory(device,buffer,memory,0),"Bind shader replay memory");checked(vkMapMemory(device,memory,0,size,0,&mapped),"Map shader replay memory");if(data&&count)std::memcpy(mapped,data,count);else std::memset(mapped,0,size);
        }
        ~Buffer(){if(mapped)vkUnmapMemory(device,memory);if(buffer)vkDestroyBuffer(device,buffer,nullptr);if(memory)vkFreeMemory(device,memory,nullptr);}
    };
    std::unique_ptr<Buffer> retainedVideo_;
    alpha::gpu::EncodedUploadCache retainedUploads_;
    alpha::gpu::PreparedUploadState preparedUploads_;
    bool incrementalVideo_=false;
public:
    std::vector<std::uint32_t> pixels;
    alpha::gpu::UploadStats lastUpload;
    void incrementalVideo(bool enabled){incrementalVideo_=enabled;retainedUploads_.invalidate();retainedVideo_.reset();}
    explicit ComputeDevice(const std::string& draw,const std::string& encode){
        if(!context_.create({},false))throw std::runtime_error(context_.error());auto device=context_.device();
        VkDescriptorSetLayoutBinding bindings[8]{};for(unsigned i=0;i<8;++i){bindings[i].binding=i;bindings[i].descriptorType=i>=6?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;bindings[i].descriptorCount=1;bindings[i].stageFlags=VK_SHADER_STAGE_COMPUTE_BIT;}
        VkDescriptorSetLayoutCreateInfo d{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};d.bindingCount=8;d.pBindings=bindings;checked(vkCreateDescriptorSetLayout(device,&d,nullptr,&descriptorLayout_),"Create shader replay descriptors");VkPipelineLayoutCreateInfo l{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};l.setLayoutCount=1;l.pSetLayouts=&descriptorLayout_;checked(vkCreatePipelineLayout(device,&l,nullptr,&layout_),"Create shader replay layout");
        VkDescriptorPoolSize sizes[]={{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,6},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,2}};VkDescriptorPoolCreateInfo p{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};p.maxSets=1;p.poolSizeCount=2;p.pPoolSizes=sizes;checked(vkCreateDescriptorPool(device,&p,nullptr,&pool_),"Create shader replay pool");VkDescriptorSetAllocateInfo sa{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};sa.descriptorPool=pool_;sa.descriptorSetCount=1;sa.pSetLayouts=&descriptorLayout_;checked(vkAllocateDescriptorSets(device,&sa,&descriptors_),"Allocate shader replay descriptors");
        unsigned i=0;for(const auto& name:{draw,encode}){auto code=words(name);VkShaderModuleCreateInfo s{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};s.codeSize=code.size()*4;s.pCode=code.data();checked(vkCreateShaderModule(device,&s,nullptr,&shaders_[i]),"Create native shader module");VkComputePipelineCreateInfo c{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};c.layout=layout_;c.stage={VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};c.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;c.stage.module=shaders_[i];c.stage.pName="main";checked(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&c,nullptr,&pipelines_[i]),"Create native shader pipeline");++i;}
        VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};cp.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;cp.queueFamilyIndex=context_.queue_family();checked(vkCreateCommandPool(device,&cp,nullptr,&commands_),"Create native shader command pool");VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ca.commandPool=commands_;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;checked(vkAllocateCommandBuffers(device,&ca,&command_),"Allocate native shader command");
    }
    ~ComputeDevice(){auto d=context_.device();vkDeviceWaitIdle(d);vkDestroyCommandPool(d,commands_,nullptr);for(auto p:pipelines_)vkDestroyPipeline(d,p,nullptr);for(auto s:shaders_)vkDestroyShaderModule(d,s,nullptr);vkDestroyDescriptorPool(d,pool_,nullptr);vkDestroyPipelineLayout(d,layout_,nullptr);vkDestroyDescriptorSetLayout(d,descriptorLayout_,nullptr);}
    std::vector<std::uint32_t> submit(const DrawPacket& p){
        const unsigned count=p.width*p.height;std::array<std::uint32_t,4> draw{p.width,p.height,unsigned(p.videoBytes()-1),0},encode{p.width,p.height,unsigned(p.destination.format),p.destination.alpha_threshold};
        const void* data[]={p.commands.data(),p.videoData(),p.registers.data(),p.tiles.data(),nullptr,nullptr,draw.data(),encode.data()};std::size_t bytes[]={p.commands.size()*160,p.videoBytes(),p.registers.size()*4,p.tiles.size()*4,count*4u,count*4u,16,16};
        std::array<std::unique_ptr<Buffer>,8> buffers;VkDescriptorBufferInfo info[8]{};VkWriteDescriptorSet writes[8]{};
        for(unsigned i=0;i<8;++i){
            Buffer* buffer;
            if(i==1&&incrementalVideo_){
                if(!retainedVideo_||retainedVideo_->size!=bytes[i]){retainedVideo_=std::make_unique<Buffer>(context_,nullptr,bytes[i],false);retainedUploads_.invalidate();preparedUploads_.invalidate();}
                auto upload=[&](auto first,auto words,const auto* source){std::memcpy(static_cast<std::uint8_t*>(retainedVideo_->mapped)+first*4,source,words*4);};
                if(p.prepared_video){retainedUploads_.invalidate();lastUpload=preparedUploads_.update(p.prepared_video,upload);}
                else{preparedUploads_.invalidate();lastUpload=retainedUploads_.update(p.video_memory,upload);}buffer=retainedVideo_.get();
            }else{buffers[i]=std::make_unique<Buffer>(context_,data[i],bytes[i],i>=6);buffer=buffers[i].get();if(i==1)lastUpload={bytes[i],1};}
            info[i]={buffer->buffer,0,buffer->size};writes[i]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};writes[i].dstSet=descriptors_;writes[i].dstBinding=i;writes[i].descriptorCount=1;writes[i].descriptorType=i>=6?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;writes[i].pBufferInfo=&info[i];}
        auto device=context_.device();vkUpdateDescriptorSets(device,8,writes,0,nullptr);checked(vkResetCommandBuffer(command_,0),"Reset native shader command");VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};checked(vkBeginCommandBuffer(command_,&bi),"Begin native shader replay");vkCmdBindDescriptorSets(command_,VK_PIPELINE_BIND_POINT_COMPUTE,layout_,0,1,&descriptors_,0,nullptr);vkCmdBindPipeline(command_,VK_PIPELINE_BIND_POINT_COMPUTE,pipelines_[0]);vkCmdDispatch(command_,(p.width+15)/16,(p.height+15)/16,1);
        VkMemoryBarrier b{VK_STRUCTURE_TYPE_MEMORY_BARRIER};b.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;b.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;vkCmdPipelineBarrier(command_,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&b,0,nullptr,0,nullptr);
        const unsigned fmt=unsigned(p.destination.format),bpp=fmt==2?3:fmt==3?4:2,encodedWords=(count*bpp+3)/4;vkCmdBindPipeline(command_,VK_PIPELINE_BIND_POINT_COMPUTE,pipelines_[1]);vkCmdDispatch(command_,(encodedWords+63)/64,1,1);
        b.dstAccessMask=VK_ACCESS_HOST_READ_BIT;vkCmdPipelineBarrier(command_,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&b,0,nullptr,0,nullptr);checked(vkEndCommandBuffer(command_),"End native shader replay");VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&command_;checked(vkQueueSubmit(context_.queue(),1,&submit,VK_NULL_HANDLE),"Submit native shader replay");checked(vkQueueWaitIdle(context_.queue()),"Wait native shader replay");
        pixels.resize(count);std::memcpy(pixels.data(),buffers[4]->mapped,count*4);std::vector<std::uint32_t> feedback(encodedWords);std::memcpy(feedback.data(),buffers[5]->mapped,encodedWords*4);return feedback;
    }
};
}
