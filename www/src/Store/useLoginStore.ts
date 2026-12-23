import { create } from 'zustand';

type State = {
	loginRequired: boolean;
};

const useLoginStore = create<State>()(() => ({ loginRequired: false }));

export default useLoginStore;
