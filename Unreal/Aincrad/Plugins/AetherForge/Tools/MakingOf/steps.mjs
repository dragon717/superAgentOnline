// Strike times for the mix come from the same stance transitions as the gait.
import {stride,duration} from './timeline.js';
let events=[],prev=-1,launch=32.3;
for(let i=Math.ceil(launch*480);i<duration*480;++i){
 const now=i/480,g=stride(now),h=Math.floor(g.phase*2);
 if(h!==prev&&now>32.81){
    events.push({at:now,side:h%2,run:g.run,world:now>42.2});
 }
 prev=h
}
process.stdout.write(JSON.stringify(events))
