



// Buffer cache.

// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.

// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"
struct hash_entry{
  struct buf* next;
  struct spinlock lock;
}hash[HASH_SIZE];

struct {
  struct spinlock lock;
  struct buf buf[NBUF];

  // Linked list of all buffers, through prev/next.
  // Sorted by how recently the buffer was used.
  // head.next is most recent, head.prev is least.
  struct buf head;
} bcache;
void
binit(void)
{
  struct buf *b;

  initlock(&bcache.lock, "bcache");
  for(int i=0;i<HASH_SIZE;i++){
      hash[i].next=0;
      char x[13]="bcache.hash";
      initlock(&hash[i].lock, x);
  }
  // Create linked list of buffers
  bcache.head.prev = &bcache.head;
  bcache.head.next = &bcache.head;
  for(b = bcache.buf; b < bcache.buf+NBUF; b++){
    b->next = bcache.head.next;
    b->prev = &bcache.head;
    b->next_chain=0;
    b->prev_chain=0;
    b->ticks=0;
    b->blockno=-1;
    initsleeplock(&b->lock, "buffer");
    bcache.head.next->prev = b;
    bcache.head.next = b;
  }
}



// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*

bget(uint dev, uint blockno)
{
  struct buf *b;
  int n=blockno%HASH_SIZE;
  int i=0;
  while(i<=6){
  acquire(&hash[n].lock);
  b=hash[n].next;
  while((uint64)b!=0){
    if(b->blockno==blockno){
      b->refcnt++;
      release(&hash[n].lock);
      acquiresleep(&b->lock);

      return b;
    }
    b=b->next_chain;
  }
  release(&hash[n].lock);
  
  acquire(&bcache.lock);
  
  struct buf* min=(bcache.head.prev);
  acquire(&hash[min->blockno%HASH_SIZE].lock);
  while(min->refcnt!=0&&min!= &bcache.head){
    release(&hash[min->blockno%HASH_SIZE].lock);
    min=min->prev;
    acquire(&hash[min->blockno%HASH_SIZE].lock);
   
  }
  for(b=(bcache.head.prev)->prev;b != &bcache.head; b = b->prev){
    
    if(b->refcnt==0&&b!=min){

      if(b->blockno==-1){
     
        release(&hash[min->blockno%HASH_SIZE].lock);

        acquire(&hash[n].lock);
        // jd
        b->blockno=blockno;
        b->next_chain=hash[n].next;
        b->prev_chain=0;
        hash[n].next=b;
        b->refcnt = 1;
        b->valid = 0;
        b->dev = dev;
        
        // adding to the new chain
        release(&hash[n].lock);

        release(&bcache.lock);
        acquiresleep(&b->lock);
        return b;
      }

      if(b->blockno%HASH_SIZE!=min->blockno%HASH_SIZE){
        acquire(&hash[b->blockno%HASH_SIZE].lock);
        if(b->refcnt!=0){
          release(&hash[b->blockno%HASH_SIZE].lock);
        continue;
        }
        if(min->ticks>b->ticks){
          release(&hash[min->blockno%HASH_SIZE].lock);
          min=b;
        }else{
          release(&hash[b->blockno%HASH_SIZE].lock);
        }
        
      }else{
        if(b->refcnt!=0){
         
        continue;
        }
        if(min->ticks>b->ticks){
          min=b;
        }
      }




      
      }
  }
  if(min->refcnt==0){
    if(min->prev_chain==0){ 
      // acquire(&hash[min->blockno%HASH_SIZE].lock);

       if(min->next_chain==0){
        hash[min->blockno%HASH_SIZE].next=0;
      }else{
      min->next_chain->prev_chain=0;
      hash[min->blockno%HASH_SIZE].next=min->next_chain;}
    }else if(min->next_chain==0){
      min->prev_chain->next_chain=0;
    }
    else{
      min->prev_chain->next_chain=min->next_chain;
      min->next_chain->prev_chain=min->prev_chain;
    
    }
    int prev_list=min->blockno%HASH_SIZE;
 
    min->blockno=blockno;

 
    release(&hash[prev_list].lock);
    acquire(&hash[n].lock);
    min->next_chain=hash[n].next;
    min->prev_chain=0;
    hash[n].next=min;
    min->refcnt = 1;
    min->valid = 0;
    min->dev = dev;
    release(&hash[n].lock);
    release(&bcache.lock);
    acquiresleep(&min->lock);
    return min;
    
  }
  release(&hash[min->blockno%HASH_SIZE].lock);

  release(&bcache.lock);
  i++;
}

   for(int i=0;i<=NBUF;i++){
    printf("blockno: %d, refcount: %d\n",bcache.buf[i].blockno,bcache.buf[i].refcnt);
   }
   panic("bget: no buffers");
}

// static struct buf*
// bget(uint dev, uint blockno)
// {
//   struct buf *b;
//   int n=blockno%HASH_SIZE;
  
//   //("acq1 %d\n",n);
//   acquire(&hash[n].lock);
//   b=hash[n].next;

//     while((uint64)b!=0){
//     if(b->blockno==blockno){
//       b->refcnt++;

//       //printf("rel1 %d\n",n);
//       release(&hash[n].lock);
//       acquiresleep(&b->lock);

//       return b;
//     }
//     b=b->next_chain;
//   }

  

  
  
//   //printf("rel1 %d\n",n);
//   release(&hash[n].lock);
  

//   acquire(&bcache.lock);
  
  
//   for(b=(bcache.head.prev);b != &bcache.head; b = b->prev){
//     if(b->refcnt==0){

//       if(b->blockno==-1){
        
//         //printf("acq2 %d\n",n);
//         acquire(&hash[n].lock);
        
        
//         b->blockno=blockno;
//         b->next_chain=hash[n].next;
//         b->prev_chain=0;
//         hash[n].next=b;
//         b->refcnt = 1;
//         b->valid = 0;
//         b->dev = dev;
        
//         // adding to the new chain

//         //printf("rel2 %d\n",n);
//         release(&hash[n].lock);
//         release(&bcache.lock);
//         acquiresleep(&b->lock);
//         return b;
//       }
//       //printf("acq3 %d\n",b->blockno%HASH_SIZE);
//       acquire(&hash[b->blockno%HASH_SIZE].lock);
//       if(b->refcnt==0){
//         if(b->prev_chain==0){
//           //
//           if(b->next_chain==0){
//             hash[b->blockno%HASH_SIZE].next=0;
//           }else{
//             b->next_chain->prev_chain=0;
//             hash[b->blockno%HASH_SIZE].next=b->next_chain;}
//             //
//         }else if(b->next_chain==0){
//           b->prev_chain->next_chain=0;
//         }
//         else{
//           b->prev_chain->next_chain=b->next_chain;
//           b->next_chain->prev_chain=b->prev_chain;
        
//         }
//         int prev_list=b->blockno%HASH_SIZE;
 
//         b->blockno=blockno;

//         //printf("rel3 %d\n",prev_list);
//         release(&hash[prev_list].lock);

//       //printf("acq4 %d\n",n);
//         acquire(&hash[n].lock);
//         b->next_chain=hash[n].next;
//         b->prev_chain=0;
//         hash[n].next=b;
//         b->refcnt = 1;
//         b->valid = 0;
//         b->dev = dev;
        
//         //printf("rel4 %d\n",n);
//         release(&hash[n].lock);

//         release(&bcache.lock);
//         acquiresleep(&b->lock);
//         return b;
        

        

//         }

//         //printf("rel3 %d\n",b->blockno%HASH_SIZE);
//         release(&hash[b->blockno%HASH_SIZE].lock);
        
//       }



      
//     }
  
  
    
    
 
    
  























//   // acquire(&bcache.lock);

//   // // Is the block already cached?
//   // for(b = bcache.head.next; b != &bcache.head; b = b->next){
//   //   if(b->dev == dev && b->blockno == blockno){
//   //     b->refcnt++;
//   //     release(&bcache.lock);
//   //     acquiresleep(&b->lock);
//   //     return b;
//   //   }
//   // }

//   // // Not cached.
//   // // Recycle the least recently used (LRU) unused buffer.
//   // for(b = bcache.head.prev; b != &bcache.head; b = b->prev){
//   //   if(b->refcnt == 0) {
//   //     b->dev = dev;
//   //     b->blockno = blockno;
//   //     b->valid = 0;
//   //     b->refcnt = 1;
//   //     release(&bcache.lock);
//   //     acquiresleep(&b->lock);
//   //     return b;
//   //   }
//   // }
//    panic("bget: no buffers");
// }

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
  
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);
  acquire(&hash[b->blockno%HASH_SIZE].lock);
  b->refcnt--;
  b->ticks=ticks;
  release(&hash[b->blockno%HASH_SIZE].lock);
}

void
bpin(struct buf *b) {
  
  acquire(&hash[b->blockno%HASH_SIZE].lock);
  b->refcnt++;
  release(&hash[b->blockno%HASH_SIZE].lock);
}

void
bunpin(struct buf *b) {
  
  acquire(&hash[b->blockno%HASH_SIZE].lock);
  b->refcnt--;
  release(&hash[b->blockno%HASH_SIZE].lock);}







































// // Buffer cache.
// //
// // The buffer cache is a linked list of buf structures holding
// // cached copies of disk block contents.  Caching disk blocks
// // in memory reduces the number of disk reads and also provides
// // a synchronization point for disk blocks used by multiple processes.
// //
// // Interface:
// // * To get a buffer for a particular disk block, call bread.
// // * After changing buffer data, call bwrite to write it to disk.
// // * When done with the buffer, call brelse.
// // * Do not use the buffer after calling brelse.
// // * Only one process at a time can use a buffer,
// //     so do not keep them longer than necessary.


// #include "types.h"
// #include "param.h"
// #include "spinlock.h"
// #include "sleeplock.h"
// #include "riscv.h"
// #include "defs.h"
// #include "fs.h"
// #include "buf.h"

// struct {
//   struct spinlock lock;
//   struct buf buf[NBUF];

//   // Linked list of all buffers, through prev/next.
//   // Sorted by how recently the buffer was used.
//   // head.next is most recent, head.prev is least.
//   struct buf head;
// } bcache;

// void
// binit(void)
// {
//   struct buf *b;

//   initlock(&bcache.lock, "bcache");

//   // Create linked list of buffers
//   bcache.head.prev = &bcache.head;
//   bcache.head.next = &bcache.head;
//   for(b = bcache.buf; b < bcache.buf+NBUF; b++){
//     b->next = bcache.head.next;
//     b->prev = &bcache.head;
//     initsleeplock(&b->lock, "buffer");
//     bcache.head.next->prev = b;
//     bcache.head.next = b;
//   }
// }

// // Look through buffer cache for block on device dev.
// // If not found, allocate a buffer.
// // In either case, return locked buffer.
// static struct buf*
// bget(uint dev, uint blockno)
// {
//   struct buf *b;

//   acquire(&bcache.lock);

//   // Is the block already cached?
//   for(b = bcache.head.next; b != &bcache.head; b = b->next){
//     if(b->dev == dev && b->blockno == blockno){
//       b->refcnt++;
//       release(&bcache.lock);
//       acquiresleep(&b->lock);
//       return b;
//     }
//   }

//   // Not cached.
//   // Recycle the least recently used (LRU) unused buffer.
//   for(b = bcache.head.prev; b != &bcache.head; b = b->prev){
//     if(b->refcnt == 0) {
//       b->dev = dev;
//       b->blockno = blockno;
//       b->valid = 0;
//       b->refcnt = 1;
//       release(&bcache.lock);
//       acquiresleep(&b->lock);
//       return b;
//     }
//   }
//   panic("bget: no buffers");
// }

// // Return a locked buf with the contents of the indicated block.
// struct buf*
// bread(uint dev, uint blockno)
// {
//   struct buf *b;

//   b = bget(dev, blockno);
//   if(!b->valid) {
//     virtio_disk_rw(b, 0);
//     b->valid = 1;
//   }
//   return b;
  
// }

// // Write b's contents to disk.  Must be locked.
// void
// bwrite(struct buf *b)
// {
//   if(!holdingsleep(&b->lock))
//     panic("bwrite");
//   virtio_disk_rw(b, 1);
// }

// // Release a locked buffer.
// // Move to the head of the most-recently-used list.
// void
// brelse(struct buf *b)
// {
//   if(!holdingsleep(&b->lock))
//     panic("brelse");

//   releasesleep(&b->lock);

//   acquire(&bcache.lock);
//   b->refcnt--;
//   if (b->refcnt == 0) {
//     // no one is waiting for it.
//     b->next->prev = b->prev;
//     b->prev->next = b->next;
//     b->next = bcache.head.next;
//     b->prev = &bcache.head;
//     bcache.head.next->prev = b;
//     bcache.head.next = b;
//   }
  
//   release(&bcache.lock);
// }

// void
// bpin(struct buf *b) {
//   acquire(&bcache.lock);
//   b->refcnt++;
//   release(&bcache.lock);
// }

// void
// bunpin(struct buf *b) {
//   acquire(&bcache.lock);
//   b->refcnt--;
//   release(&bcache.lock);
// }


