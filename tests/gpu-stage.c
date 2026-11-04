// Execute the actual RV32 VM SPIR-V on desktop Vulkan; never accesses console.
// argv: initial-memory shader output-memory report max-batches target-frames
#include <vulkan/vulkan.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Failed: %s at %d\n",#x,__LINE__);exit(1);}}while(0)
#define VK(x) do{VkResult r=(x);if(r){fprintf(stderr,"Vulkan %s: %d\n",#x,r);exit(1);}}while(0)
static void *read_file(const char *name,size_t *length){FILE*f=fopen(name,"rb");CHECK(f);CHECK(!fseek(f,0,SEEK_END));long n=ftell(f);CHECK(n>0&&n<=128*1024*1024);rewind(f);void*p=malloc(n);CHECK(p&&fread(p,1,n,f)==(size_t)n);fclose(f);*length=n;return p;}
static VkPipeline pipeline(VkDevice device,VkPipelineLayout layout,const char *file){
 size_t len;void*code=read_file(file,&len);CHECK(!(len%4));
 VkShaderModuleCreateInfo mi={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=len,.pCode=code};VkShaderModule module;VK(vkCreateShaderModule(device,&mi,0,&module));free(code);
 VkComputePipelineCreateInfo pi={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.layout=layout,
 .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=module,.pName="main"}};
 VkPipeline result;VK(vkCreateComputePipelines(device,0,1,&pi,0,&result));vkDestroyShaderModule(device,module,0);return result;
}
int main(int argc,char**argv){
 CHECK(argc==7);unsigned batches=strtoul(argv[5],0,10),target=strtoul(argv[6],0,10);CHECK(batches>0&&batches<=1000000&&target>0&&target<=3600);
 size_t imageLen;void*image=read_file(argv[1],&imageLen);CHECK(imageLen<=128*1024*1024);
 size_t len=1024;void*initial=calloc(1,len);CHECK(initial);((uint32_t*)initial)[8]=1;
 VkApplicationInfo ai={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="PureDOOM GPU VM verification",.apiVersion=VK_API_VERSION_1_0};
 VkInstanceCreateInfo ici={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&ai};VkInstance instance;VK(vkCreateInstance(&ici,0,&instance));
 uint32_t count=0;VK(vkEnumeratePhysicalDevices(instance,&count,0));CHECK(count>0&&count<=16);VkPhysicalDevice devices[16];VK(vkEnumeratePhysicalDevices(instance,&count,devices));VkPhysicalDevice physical=devices[0];
 for(unsigned i=0;i<count;i++){VkPhysicalDeviceProperties p;vkGetPhysicalDeviceProperties(devices[i],&p);if(p.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU||p.deviceType==VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU){physical=devices[i];break;}}
 VkPhysicalDeviceProperties props;vkGetPhysicalDeviceProperties(physical,&props);fprintf(stderr,"Device: %s (type %u)\n",props.deviceName,props.deviceType);
 vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,0);CHECK(count<=64);VkQueueFamilyProperties families[64];vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,families);unsigned family=0;while(family<count&&!(families[family].queueFlags&VK_QUEUE_COMPUTE_BIT))family++;CHECK(family<count);
 float priority=1;VkDeviceQueueCreateInfo qi={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
 VkDeviceCreateInfo di={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&qi};VkDevice device;VK(vkCreateDevice(physical,&di,0,&device));VkQueue queue;vkGetDeviceQueue(device,family,0,&queue);
 VkBufferCreateInfo bi={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=8*1024*1024,.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};VkBuffer buffer;VK(vkCreateBuffer(device,&bi,0,&buffer));
 VkMemoryRequirements req;vkGetBufferMemoryRequirements(device,buffer,&req);VkPhysicalDeviceMemoryProperties mp;vkGetPhysicalDeviceMemoryProperties(physical,&mp);unsigned type=0;for(;type<mp.memoryTypeCount;type++)if((req.memoryTypeBits&(1u<<type))&&(mp.memoryTypes[type].propertyFlags&6)==6)break;CHECK(type<mp.memoryTypeCount);
 VkMemoryAllocateInfo mai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=type};VkDeviceMemory memory;VK(vkAllocateMemory(device,&mai,0,&memory));VK(vkBindBufferMemory(device,buffer,memory,0));uint32_t*mapped;VK(vkMapMemory(device,memory,0,bi.size,0,(void**)&mapped));memset(mapped,0,bi.size);memcpy(mapped,initial,len);free(initial);if(getenv("DOOM_CONTROL_IN")){size_t cl;void*ci=read_file(getenv("DOOM_CONTROL_IN"),&cl);CHECK(cl<=bi.size);memcpy(mapped,ci,cl);free(ci);}
 VkBufferCreateInfo pbi=bi;pbi.size=imageLen;VkBuffer privateBuffer;VK(vkCreateBuffer(device,&pbi,0,&privateBuffer));
 VkMemoryRequirements preq;vkGetBufferMemoryRequirements(device,privateBuffer,&preq);unsigned ptype=0;for(;ptype<mp.memoryTypeCount;ptype++)if((preq.memoryTypeBits&(1u<<ptype))&&(mp.memoryTypes[ptype].propertyFlags&6)==6)break;CHECK(ptype<mp.memoryTypeCount);
 VkMemoryAllocateInfo pmai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=preq.size,.memoryTypeIndex=ptype};VkDeviceMemory privateMemory;VK(vkAllocateMemory(device,&pmai,0,&privateMemory));VK(vkBindBufferMemory(device,privateBuffer,privateMemory,0));uint32_t*vm;VK(vkMapMemory(device,privateMemory,0,pbi.size,0,(void**)&vm));memset(vm,0,pbi.size);memcpy(vm,image,imageLen);free(image);
 VkDescriptorSetLayoutBinding bindings[2]={{.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT},{.binding=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT}};
 VkDescriptorSetLayoutCreateInfo sli={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};VkDescriptorSetLayout sl;VK(vkCreateDescriptorSetLayout(device,&sli,0,&sl));
 VkPipelineLayoutCreateInfo pli={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&sl};VkPipelineLayout layout;VK(vkCreatePipelineLayout(device,&pli,0,&layout));
 VkDescriptorPoolSize ps={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2};VkDescriptorPoolCreateInfo dpi={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&ps};VkDescriptorPool pool;VK(vkCreateDescriptorPool(device,&dpi,0,&pool));
 VkDescriptorSetAllocateInfo sai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&sl};VkDescriptorSet set;VK(vkAllocateDescriptorSets(device,&sai,&set));
 VkDescriptorBufferInfo dbi[2]={{buffer,0,bi.size},{privateBuffer,0,pbi.size}};VkWriteDescriptorSet writes[2];memset(writes,0,sizeof(writes));for(unsigned i=0;i<2;i++){writes[i].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;writes[i].dstSet=set;writes[i].dstBinding=i;writes[i].descriptorCount=1;writes[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;writes[i].pBufferInfo=&dbi[i];}vkUpdateDescriptorSets(device,2,writes,0,0);
 fprintf(stderr,"Compiling VM compute pipeline...\n");VkPipeline cpu=pipeline(device,layout,argv[2]);
 VkCommandPoolCreateInfo cpi={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=family};VkCommandPool cp;VK(vkCreateCommandPool(device,&cpi,0,&cp));
 VkCommandBufferAllocateInfo cai={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=cp,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};VkCommandBuffer cmd;VK(vkAllocateCommandBuffers(device,&cai,&cmd));
 VkCommandBufferBeginInfo cbi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};VK(vkBeginCommandBuffer(cmd,&cbi));
 VkMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT|VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT};
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_HOST_BIT|VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&barrier,0,0,0,0);
 vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,0);vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,cpu);
 unsigned repeats=getenv("DOOM_STAGE_REPEAT")?strtoul(getenv("DOOM_STAGE_REPEAT"),0,10):1;CHECK(repeats>=1&&repeats<=2);
 for(unsigned i=0;i<repeats;i++){vkCmdDispatch(cmd,1,1,1);VkMemoryBarrier between={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT};vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&between,0,0,0,0);}

 barrier.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&barrier,0,0,0,0);VK(vkEndCommandBuffer(cmd));
 VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
 VkFenceCreateInfo fci={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VkFence fence;VK(vkCreateFence(device,&fci,0,&fence));
 struct timespec start,end;clock_gettime(CLOCK_MONOTONIC,&start);unsigned completed=0,prevFrame=vm[39];double nextReport=0;
 for(unsigned f=0;f<batches;f++){
  if(getenv("DOOM_TEST_CLOCK")){uint64_t tick=1000000ull+(uint64_t)(f+1)*520833ull;mapped[0x700d70/4]=(uint32_t)tick;mapped[0x700d74/4]=(uint32_t)(tick>>32);mapped[0x700d78/4]=31250000;}
  if(getenv("DOOM_TEST_INPUT"))vm[42]=(vm[39]>=35&&vm[39]<105)?17:0;
  /* Preserve fixture yield flag: this tests the after-stage only. */VK(vkResetFences(device,1,&fence));VK(vkQueueSubmit(queue,1,&submit,fence));VkResult waited=vkWaitForFences(device,1,&fence,VK_TRUE,10000000000ull);if(waited){fprintf(stderr,"GPU wait failed/timeout %d\n",waited);fflush(stderr);_Exit(3);}completed++;
  clock_gettime(CLOCK_MONOTONIC,&end);double elapsed=end.tv_sec-start.tv_sec+(end.tv_nsec-start.tv_nsec)*1e-9;
  if(elapsed>=nextReport||(vm[39]!=prevFrame&&(vm[39]<=3||vm[39]==target))||vm[2]){fprintf(stderr,"batch=%u seconds=%.3f pc=0x%08x fault=%u cycles=%llu frames=%u panic=%u print=0x%x\n",completed,elapsed,vm[1],vm[2],(unsigned long long)(((uint64_t)vm[36]<<32)|vm[3]),vm[39],vm[44],vm[43]);nextReport=elapsed+2;prevFrame=vm[39];}
  if(vm[2]||vm[39]>=target)break;
 }
 clock_gettime(CLOCK_MONOTONIC,&end);double elapsed=end.tv_sec-start.tv_sec+(end.tv_nsec-start.tv_nsec)*1e-9;
 FILE*out=fopen(argv[3],"wb");CHECK(out&&fwrite(vm,1,pbi.size,out)==pbi.size);fclose(out);
 FILE*report=fopen(argv[4],"w");CHECK(report);fprintf(report,"{\"batches\":%u,\"seconds\":%.6f,\"pc\":%u,\"fault\":%u,\"cycles\":%llu,\"frames\":%u,\"indexed\":%u,\"palette\":%u,\"panic\":%u,\"lastPrint\":%u,\"lastInstruction\":%u,\"consoleExecuted\":false}\n",completed,elapsed,vm[1],vm[2],(unsigned long long)(((uint64_t)vm[36]<<32)|vm[3]),vm[39],vm[37],vm[38],vm[44],vm[43],vm[45]);fclose(report);
 if(getenv("DOOM_CONTROL_OUT")){FILE*o=fopen(getenv("DOOM_CONTROL_OUT"),"wb");CHECK(o&&fwrite(mapped,1,bi.size,o)==bi.size);fclose(o);}
 unsigned finalFault=vm[2];vkDeviceWaitIdle(device);vkDestroyFence(device,fence,0);vkDestroyCommandPool(device,cp,0);vkDestroyPipeline(device,cpu,0);vkDestroyDescriptorPool(device,pool,0);vkDestroyPipelineLayout(device,layout,0);vkDestroyDescriptorSetLayout(device,sl,0);vkUnmapMemory(device,memory);vkUnmapMemory(device,privateMemory);vkDestroyBuffer(device,buffer,0);vkDestroyBuffer(device,privateBuffer,0);vkFreeMemory(device,memory,0);vkFreeMemory(device,privateMemory,0);vkDestroyDevice(device,0);vkDestroyInstance(instance,0);return 0;
}
