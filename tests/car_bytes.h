/* For the tests of the drawing: the pictures from the resources, and a car as it lies in the memory of the Palm, to the
 * standard output, for the compiled code. */
static void Put(unsigned long v, int n) { while(n--) putchar((int)((v>>(n*8))&255)); }
static void State(const Car *c)   /* as it lies in the memory of the 68000 */
{
    int k;
    Put((unsigned long)c->x,4); Put((unsigned long)c->z,4); Put((unsigned long)c->heading,4); Put((unsigned long)c->view,4);
    Put((unsigned)c->speed&65535U,2); Put((unsigned)c->steer&65535U,2); Put(c->braking,1); Put(c->bumped,1);
    for(k=0;k<TRAFFIC;k++) { const Mover *m=&c->traffic[k]; Put(m->column,1); Put(m->row,1); Put(m->way,1); Put(m->turn,1); Put((unsigned)m->at&65535U,2); }
    Put(c->clock,2); Put(c->dice,2); Put((unsigned long)c->path,4); Put(c->type,1); Put(c->paint,1);
    Put(c->foot,1); Put(c->leaving,1); Put(c->held,1); Put((unsigned)c->nod&255U,1); Put((unsigned)c->back&65535U,2); Put((unsigned)c->slideX&65535U,2); Put((unsigned)c->slideZ&65535U,2);
    for(k=0;k<PARKED;k++) { const Parked *p=&c->parked[k]; Put((unsigned long)p->x,4); Put((unsigned long)p->z,4); Put(p->heading,2); Put(p->type,1); Put(p->paint,1); }
#define TWO(v) Put((unsigned)(v)&65535U,2)
    TWO(c->pushX); TWO(c->pushZ); TWO(c->spin); TWO(c->going); TWO(c->loose); TWO(c->late); TWO(c->beat);
    for(k=0;k<SHOVES;k++) { const Shove *s=&c->shove[k]; Put(s->who,1); Put(s->state,1); TWO(s->x); TWO(s->z); TWO(s->turn); TWO(s->vx); TWO(s->vz); TWO(s->spin); TWO(s->time); }
    for(k=0;k<FALLEN;k++) { const Fallen *f=&c->fallen[k]; TWO(f->x); TWO(f->z); TWO(f->up); TWO(f->vx); TWO(f->vz); TWO(f->vy); TWO(f->turn); TWO(f->man); TWO(f->time); Put(f->state,1); Put(f->spare,1); }
}
static void Photos(void)
{
    static CityU8 *all; unsigned i; char name[64]; FILE *f; if(all) return;
    all=malloc(2*CAR_TYPES*65536UL); assert(all);
    for(i=0;i<2*CAR_TYPES;i++) { sprintf(name,"res/cars%u.bin",i<CAR_TYPES ? i : 10-CAR_TYPES+i); f=fopen(name,"rb"); assert(f); assert(fread(all+i*65536UL,1,65536UL,f)>3); fclose(f); streetPhoto[i]=all+i*65536UL; }
    for(i=0;i<STREET_FOLK+2;i++) {
        static const char *const names[]={"folk0","folk1","folk2","folk3","folk4","folk5","player","shade","lying","crowns","ground"}; CityU8 *p=malloc(65536UL);
        sprintf(name,"res/%s.bin",names[i]); f=fopen(name,"rb"); assert(p && f); assert(fread(p,1,65536UL,f)>1000); fclose(f); if(i<STREET_FOLK) streetFolk[i]=p; else if(i==STREET_FOLK) artCrowns=p; else artGround=p;
    }
}
