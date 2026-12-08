// Mission-group IDs and state meanings documented by fthomys/AssassinsCreed2-Rich-Presence.
// Read only the local game's committed private data. Never retain an unchecked object.
static int bookStorySequence(){
 static uintptr_t groups[14]{},cursor=0x10000;
 static ULONGLONG checkAt;static int sequence;
 auto now=GetTickCount64();if(now<checkAt)return sequence;
 const DWORD table=0x01cb9c88,first=0x10001858;
 auto sample=[&](){
   int active=0,complete=0;
   for(int i=0;i<14;i++){
     DWORD fields[9]{};
     if(!groups[i]||!ReadProcessMemory(GetCurrentProcess(),(void*)groups[i],fields,sizeof(fields),nullptr)||fields[0]!=table||fields[1]!=first+i){groups[i]=0;return 0;}
     if(fields[8]==2){if(active)return 0;active=i+1;}if(fields[8]==3)complete++;
   }
   return active?active:(complete==14?14:0);
 };
 int current=sample();
 if(current){if(sequence!=current)note("codex story sequence=%d",current);sequence=current;checkAt=now+1000;return sequence;}
 sequence=0;
 static DWORD chunk[32768];size_t budget=2*1024*1024;
 while(budget&&cursor<0x80000000u){
   MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery((void*)cursor,&m,sizeof(m)))break;
   uintptr_t end=(uintptr_t)m.BaseAddress+m.RegionSize;if(end<=cursor)break;
   if(m.State!=MEM_COMMIT||m.Type!=MEM_PRIVATE||m.Protect!=PAGE_READWRITE){cursor=end;continue;}
   size_t n=std::min<size_t>({sizeof(chunk),end-cursor,budget});
   if(ReadProcessMemory(GetCurrentProcess(),(void*)cursor,chunk,n,nullptr)){
     for(size_t i=0;i+1<n/4;i++)if(chunk[i]==table&&chunk[i+1]-first<14)groups[chunk[i+1]-first]=cursor+i*4;
   }
   // Overlap one word across chunks so an adjacent table / ID pair stays intact.
   cursor+=(cursor+n<end&&n>4?n-4:n);budget-=n;
 }
 if(cursor>=0x80000000u){cursor=0x10000;checkAt=now+500;}
 return 0;
}
