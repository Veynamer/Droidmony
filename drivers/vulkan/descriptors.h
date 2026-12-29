// Descriptor bindings overwritten by the private HPS pipelines are restored in
// recording order. Copy dynamic offsets as well as handles, since the caller's
// arrays need only live until vkCmdBindDescriptorSets returns.
struct DescriptorBindings {
 struct Bind {
  Bind*next; VkPipelineBindPoint point; VkPipelineLayout layout;
  u32 first,count,offsetCount;
  VkDescriptorSet*sets(){ return (VkDescriptorSet*)(this+1); }
  u32*offsets(){ return (u32*)(sets()+count); }
 };
 Bind*head;
 void clear(){ while(head){ Bind*b=head; head=b->next; free(b); } }
 bool remember(VkPipelineBindPoint point,VkPipelineLayout layout,u32 first,u32 count,const VkDescriptorSet*sets,u32 offsetCount,const u32*offsets){
  if(!count)return true;
  size_t bytes=sizeof(Bind)+(size_t)count*sizeof(VkDescriptorSet)+(size_t)offsetCount*sizeof(u32);
  Bind*b=(Bind*)malloc(bytes); if(!b)return false;
  *b={nullptr,point,layout,first,count,offsetCount};
  memcpy(b->sets(),sets,(size_t)count*sizeof(VkDescriptorSet));
  if(offsetCount)memcpy(b->offsets(),offsets,(size_t)offsetCount*sizeof(u32));
  // A later bind replacing an entire earlier range makes that record redundant.
  // Partially overlapping ranges remain ordered, including their dynamic offsets.
  Bind**at=&head;
  while(*at){ Bind*old=*at;
   if(old->point==point&&first<=old->first&&(u64)first+count>=(u64)old->first+old->count){ *at=old->next; free(old); }
   else at=&old->next;
  }
  *at=b; return true;
 }
 void replay(VkCommandBuffer c,PFN_vkCmdBindDescriptorSets bind){
  for(Bind*b=head;b;b=b->next)bind(c,b->point,b->layout,b->first,b->count,b->sets(),b->offsetCount,b->offsets());
 }
};
